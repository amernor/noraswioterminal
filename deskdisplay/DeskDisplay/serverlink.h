// The connection to the desk server, shared by texts and music.
// Plain http (the Wi-Fi chip can't do https with workers.dev), one connection kept open.
// Every request gives up after a few seconds, so a bad connection can't freeze the screen.
#pragma once
#include "rpcWiFi.h"
#include "common.h"
#include "network.h"
#include "secrets.h"

WiFiClient server;
unsigned long lastAnswer = 0;          // when the server last answered properly
String serverProblem = "not checked yet";

const char *TIMED_OUT = "\x01";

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
  return TIMED_OUT;
}

// Reads exactly count bytes into out. Returns how many arrived.
long readInto(uint8_t *out, long count) {
  long got = 0;
  unsigned long start = millis();
  while (got < count && millis() - start < 3000) {
    int n = server.available();
    if (n > 0) {
      got += server.read(out + got, min((long)n, count - got));
      start = millis();
    } else {
      delay(2);
    }
  }
  return got;
}

void dropConnection(const String &problem) {
  serverProblem = problem;
  note("server: " + problem);
  server.stop();
}

// Sends a request and reads the answer's headers.
// Returns the status (200, 403, ...) or -1 if it failed. length is -1 when the body is chunked.
int startRequest(const char *method, const String &path, long &length) {
  if (!server.connected()) {
    server.stop();
    unsigned long start = millis();
    if (!server.connect(SERVER_HOST, 80, 3000)) {
      serverProblem = "can't connect";
      note("server: can't connect");
      return -1;
    }
    note("server: connected in " + String(millis() - start) + " ms");
  }
  server.print(String(method) + " " + path + " HTTP/1.1\r\nHost: " + SERVER_HOST +
               "\r\nX-Code: " + WIO_CODE + "\r\nContent-Length: 0\r\nConnection: keep-alive\r\n\r\n");

  String status = readLine();
  if (status == TIMED_OUT) { dropConnection("no answer"); return -1; }
  length = -2;
  while (true) {
    String header = readLine();
    if (header == TIMED_OUT) { dropConnection("answer cut off"); return -1; }
    if (header == "") break;
    header.toLowerCase();
    if (header.startsWith("content-length:")) length = header.substring(15).toInt();
    if (header.startsWith("transfer-encoding:") && header.indexOf("chunked") > 0) length = -1;
  }
  if (length == -2) { dropConnection("odd answer"); return -1; }
  int code = status.substring(status.indexOf(' ') + 1).toInt();
  if (code == 403) serverProblem = "wrong code";
  return code;
}

// Reads the body into out (at most max bytes). Returns its size, or -1 if it didn't fit or broke.
long readBody(long length, uint8_t *out, long max) {
  if (length >= 0) {
    if (length > max) { dropConnection("answer too big"); return -1; }
    if (readInto(out, length) != length) { dropConnection("answer cut off"); return -1; }
    return length;
  }
  long total = 0;                      // chunked: pieces, each led by its size in hex
  while (true) {
    String sizeLine = readLine();
    if (sizeLine == TIMED_OUT) { dropConnection("answer cut off"); return -1; }
    long size = strtol(sizeLine.c_str(), nullptr, 16);
    if (size <= 0) { readLine(); return total; }
    if (total + size > max) { dropConnection("answer too big"); return -1; }
    if (readInto(out + total, size) != size) { dropConnection("answer cut off"); return -1; }
    total += size;
    readLine();                        // the line break after each piece
  }
}

// A request whose answer is text. Returns true if the server answered 200.
bool serverText(const char *method, const String &path, String &body) {
  long length;
  int code = startRequest(method, path, length);
  if (code < 0) return false;
  static uint8_t buffer[2600];         // texts are at most ~2.2 KB as hex
  long n = readBody(length, buffer, sizeof(buffer) - 1);
  if (n < 0) return false;
  buffer[n] = 0;
  body = (char *)buffer;
  if (code != 200) {
    if (code != 403) serverProblem = "server said " + String(code);
    note("server: " + String(method) + " " + path + " -> " + String(code));
    return false;
  }
  serverProblem = "";
  lastAnswer = millis();
  return true;
}

// ---- Unscrambling (see deskcrypto.h and server/src/util.js) ----
#include "deskcrypto.h"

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

// Splits text into lines. Returns how many it found (at most max).
int splitLines(const String &text, String *lines, int max) {
  int count = 0, start = 0;
  while (count < max) {
    int nl = text.indexOf('\n', start);
    if (nl < 0) { lines[count++] = text.substring(start); break; }
    lines[count++] = text.substring(start, nl);
    start = nl + 1;
  }
  return count;
}
