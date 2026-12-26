// Texts: checks the desk server every 5 seconds for a new iPhone text.
// The connection and unscrambling are in serverlink.h.
// When one arrives it takes over the screen with one beep:
//   "New text from aborshawn"   middle button: show/hide the message
//                               left or right button: back to what was on screen
#pragma once
#include "common.h"
#include "network.h"
#include "serverlink.h"

// ---------- Things to play with ----------
struct Person { const char *name; uint16_t color; };
Person people[] = {
  { "aborshawn", 0xFB56 },             // pink
};
const uint16_t UNKNOWN_COLOR = TEXT;   // anyone not in the list
const unsigned long CHECK_EVERY = 5000;
const bool BEEP = true;
// -----------------------------------------

unsigned long lastCheck = 0;
bool firstCheck = true;
String lastSeenId = "";

bool textWaiting = false;              // DeskDisplay.ino switches to the text when true
bool textShowing = false;
bool messageRevealed = false;
String textFrom = "";
String textMessage = "";
bool haveText = false;                 // for the Home tile
bool textUnread = false;
unsigned long textReceivedAt = 0;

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
    haveText = true;
    textUnread = true;
    textReceivedAt = millis();
    note("texts: new text from " + from);
  }
}

// Runs in every mode
void textsBackground(unsigned long now) {
  if (!wifiConnected) return;
  if (lastCheck != 0 && now - lastCheck < CHECK_EVERY) return;
  lastCheck = now;
  String body;
  if (serverText("GET", "/latest", body)) handleAnswer(body);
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
void textStart(bool withBeep = true) {
  textWaiting = false;
  textShowing = true;
  drawText();
  if (withBeep) beep();
}

// Returns true when the text should close
bool textPress(Button b) {
  if (b == MIDDLE_BUTTON) {
    messageRevealed = !messageRevealed;
    drawText();
    return false;
  }
  textShowing = false;
  textUnread = false;
  return true;
}
