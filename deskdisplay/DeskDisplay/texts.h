// Texts: checks the desk server every 5 seconds for a new iPhone text.
// Uses plain http (the Wi-Fi chip can't do https with workers.dev), so the server scrambles
// each answer (AES-256-CTR + HMAC-SHA256) and only this Wio has the key (DESK_KEY in secrets.h).
// When one arrives it takes over the screen with one beep:
//   "New text from aborshawn"   middle button: show/hide the message
//                               left or right button: back to what was on screen
#pragma once
#include "rpcWiFi.h"
#include "deskcrypto.h"
#include "common.h"
#include "network.h"
#include "secrets.h"

// ---------- Things to play with ----------
struct Person { const char *name; uint16_t color; };
Person people[] = {
  { "aborshawn", 0xFB56 },             // pink
};
const uint16_t UNKNOWN_COLOR = TEXT;   // anyone not in the list
const unsigned long CHECK_EVERY = 5000;
const bool BEEP = true;
// -----------------------------------------

WiFiClient server;
unsigned long lastCheck = 0;
unsigned long lastAnswer = 0;          // when the server last answered properly
String serverProblem = "not checked yet";
bool firstCheck = true;
String lastSeenId = "";

bool textWaiting = false;              // DeskDisplay.ino switches to the text when true
bool textShowing = false;
bool messageRevealed = false;
String textFrom = "";
String textMessage = "";

// ---- Talking to the server ----
// Reads one line, waiting up to 3 seconds
String readLine() {
  String line = "";
  unsigned long start = millis();
  while (millis() - start < 3000) {
    while (server.available()) {
      char c = server.read();
      if (c == '\n') { line.trim(); return line; }
      line += c;
      start = millis();
    }
    delay(2);
  }
  return "\x01";                       // timed out
}

String readBytes(long count) {
  String body = "";
  unsigned long start = millis();
  while ((long)body.length() < count && millis() - start < 3000) {
    while (server.available() && (long)body.length() < count) {
      body += (char)server.read();
      start = millis();
    }
    delay(2);
  }
  return body;
}

// Asks for /latest over one connection that stays open between checks
bool askServer(String &body) {
  if (!server.connected()) {
    server.stop();
    unsigned long start = millis();
    note("texts: connecting");
    if (!server.connect(SERVER_HOST, 80, 3000)) {      // give up after 3 seconds
      serverProblem = "can't connect";
      note("texts: connect FAILED after " + String(millis() - start) + " ms");
      return false;
    }
    note("texts: connected in " + String(millis() - start) + " ms");
  }
  unsigned long askStart = millis();
  server.print(String("GET /latest HTTP/1.1\r\nHost: ") + SERVER_HOST +
               "\r\nX-Code: " + WIO_CODE + "\r\nConnection: keep-alive\r\n\r\n");

  String status = readLine();
  if (status == "\x01") {
    serverProblem = "no answer"; note("texts: " + serverProblem);
    server.stop();
    return false;
  }
  long length = -1;
  bool chunked = false;
  while (true) {
    String header = readLine();
    if (header == "\x01") { serverProblem = "answer cut off"; note("texts: " + serverProblem); server.stop(); return false; }
    if (header == "") break;
    header.toLowerCase();
    if (header.startsWith("content-length:")) length = header.substring(15).toInt();
    if (header.startsWith("transfer-encoding:") && header.indexOf("chunked") > 0) chunked = true;
  }

  body = "";
  if (chunked) {
    while (true) {
      long size = strtol(readLine().c_str(), nullptr, 16);
      if (size <= 0) { readLine(); break; }
      body += readBytes(size);
      readLine();                      // the line break after each piece
    }
  } else if (length >= 0) {
    body = readBytes(length);
  } else {
    serverProblem = "odd answer"; note("texts: " + serverProblem);
    server.stop();
    return false;
  }

  if (status.indexOf(" 200") < 0) {
    note("texts: server said " + status);
    serverProblem = status.indexOf(" 403") >= 0 ? "wrong code" : status;
    return false;
  }
  serverProblem = "";
  lastAnswer = millis();
  note("texts: answer in " + String(millis() - askStart) + " ms: " + body.substring(0, body.indexOf('\n')));
  return true;
}

// ---- Unscrambling ----
int hexValue(char c) {
  if (c >= '0' && c <= '9') return c - '0';
  if (c >= 'a' && c <= 'f') return c - 'a' + 10;
  if (c >= 'A' && c <= 'F') return c - 'A' + 10;
  return -1;
}

// Hex text to bytes. Returns how many bytes, or -1 if it isn't hex.
int fromHex(const String &text, uint8_t *out, int maxBytes) {
  int count = text.length() / 2;
  if (text.length() % 2 || count > maxBytes) return -1;
  for (int i = 0; i < count; i++) {
    int hi = hexValue(text[2 * i]), lo = hexValue(text[2 * i + 1]);
    if (hi < 0 || lo < 0) return -1;
    out[i] = hi * 16 + lo;
  }
  return count;
}

// Answer is three hex lines: IV, scrambled text, HMAC. Fills plain, or returns false if
// anything is off (wrong key, or someone changed it on the way).
bool unscramble(const String &answer, String &plain) {
  int nl1 = answer.indexOf('\n');
  int nl2 = answer.indexOf('\n', nl1 + 1);
  if (nl1 < 0 || nl2 < 0) return false;
  String macHex = answer.substring(nl2 + 1);
  macHex.trim();

  static uint8_t key[64], signedPart[16 + 1100], mac[32], expected[32], out[1100];
  if (fromHex(DESK_KEY, key, 64) != 64) return false;
  if (fromHex(answer.substring(0, nl1), signedPart, 16) != 16) return false;
  int length = fromHex(answer.substring(nl1 + 1, nl2), signedPart + 16, 1100);
  if (length < 0) return false;
  if (fromHex(macHex, mac, 32) != 32) return false;

  // Check the HMAC first: the last 32 bytes of the key
  hmacSha256(key + 32, signedPart, 16 + length, expected);
  uint8_t diff = 0;
  for (int i = 0; i < 32; i++) diff |= mac[i] ^ expected[i];
  if (diff != 0) return false;

  // Then unscramble: the first 32 bytes of the key
  aes256Ctr(key, signedPart, signedPart + 16, out, length);
  plain = "";
  plain.reserve(length);
  for (int i = 0; i < length; i++) plain += (char)out[i];
  return true;
}

// Splits the answer: id, age in seconds, from, message (one per line)
void handleAnswer(const String &answer) {
  if (answer.startsWith("none")) { firstCheck = false; return; }
  String body;
  if (!unscramble(answer, body)) {
    serverProblem = "can't unscramble";
    note("texts: can't unscramble the answer (check DESK_KEY)");
    return;
  }
  int a = body.indexOf('\n');
  int b = body.indexOf('\n', a + 1);
  int c = body.indexOf('\n', b + 1);
  if (a < 0 || b < 0 || c < 0) return;
  String id = body.substring(0, a);
  long age = body.substring(a + 1, b).toInt();
  String from = body.substring(b + 1, c);
  String message = body.substring(c + 1);
  message.trim();

  bool isNew = id != lastSeenId;
  // Just after power-on, only show it if it arrived in the last 10 minutes
  if (firstCheck && age > 600) isNew = false;
  firstCheck = false;
  lastSeenId = id;

  if (isNew) {
    textFrom = from;
    textMessage = message;
    messageRevealed = false;
    textWaiting = true;
    note("texts: new text from " + from);
  }
}

// Runs in every mode
void textsBackground(unsigned long now) {
  if (!wifiConnected) return;
  if (lastCheck != 0 && now - lastCheck < CHECK_EVERY) return;
  lastCheck = now;
  String body;
  if (askServer(body)) handleAnswer(body);
}

// ---- Drawing ----
uint16_t colorFor(const String &name) {
  for (Person &p : people) {
    if (name.equalsIgnoreCase(p.name)) return p.color;
  }
  return UNKNOWN_COLOR;
}

// Draws text across several lines, breaking between words
void drawWrapped(const String &text, int y, int font, int maxLines) {
  int lineHeight = tft.fontHeight(font) + 4;
  String rest = text;
  for (int line = 0; line < maxLines && rest.length() > 0; line++) {
    int cut = rest.length();
    while (tft.textWidth(rest.substring(0, cut), font) > 296) {
      int space = rest.lastIndexOf(' ', cut - 1);
      cut = space > 0 ? space : cut - 1;
    }
    String piece = rest.substring(0, cut);
    rest = rest.substring(cut);
    rest.trim();
    if (line == maxLines - 1 && rest.length() > 0) piece += "...";
    tft.drawString(piece, 12, y + line * lineHeight, font);
  }
}

void drawText() {
  clearScreen();
  uint16_t color = colorFor(textFrom);
  if (!messageRevealed) {
    tft.setTextColor(DIM, BACK);
    tft.drawString("New text from", 160 - tft.textWidth("New text from", 4) / 2, 60, 4);
    tft.setTextColor(color, BACK);
    tft.setTextSize(2);
    int w = tft.textWidth(textFrom, 4);
    if (w > 300) {                     // long name: normal size
      tft.setTextSize(1);
      w = tft.textWidth(textFrom, 4);
    }
    tft.drawString(textFrom, 160 - w / 2, 100, 4);
    tft.setTextSize(1);
    tft.setTextColor(DIM, BACK);
    tft.drawString("Middle: show message    Left/Right: close", 12, 220, 2);
  } else {
    tft.setTextColor(color, BACK);
    tft.drawString(textFrom, 12, TOP + 8, 4);
    tft.setTextColor(TEXT, BACK);
    String message = textMessage.length() ? textMessage : "(no words, maybe a photo)";
    if (message.length() <= 90) drawWrapped(message, TOP + 44, 4, 5);
    else drawWrapped(message, TOP + 44, 2, 9);
    tft.setTextColor(DIM, BACK);
    tft.drawString("Middle: hide    Left/Right: close", 12, 220, 2);
  }
}

void beep() {
  if (!BEEP) return;
  analogWrite(WIO_BUZZER, 128);
  delay(150);
  analogWrite(WIO_BUZZER, 0);
}

// ---- Taking over the screen (called from DeskDisplay.ino) ----
void textStart() {
  textWaiting = false;
  textShowing = true;
  drawText();
  beep();
}

// Returns true when the text should close
bool textPress(Button b) {
  if (b == MIDDLE_BUTTON) {
    messageRevealed = !messageRevealed;
    drawText();
    return false;
  }
  textShowing = false;
  return true;
}
