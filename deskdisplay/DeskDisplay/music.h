// Music mode: the WioMusic sketch, moved in as a mode. Still needs the Mac helper
// (spotify/helper/wio_spotify.py) over USB. It keeps listening to the helper in
// every mode, so the song is up to date when you switch here.
#pragma once
#include "common.h"

const int COVER = 120;                 // album cover is 120 x 120
uint16_t cover[COVER * COVER];
bool haveCover = false;

TFT_eSprite musicInfo = TFT_eSprite(&tft);    // song title and artist
TFT_eSprite musicBottom = TFT_eSprite(&tft);  // progress bar and button labels
bool musicShowing = false;

String title  = "My first Wio song";
String artist = "The Test Screens";
String status = "Demo: start the Mac helper";
long songLength = 180;                 // seconds
long position = 42;                    // seconds, at the moment below
unsigned long positionTime = 0;
bool playing = true;

bool helperConnected = false;
unsigned long lastHeard = 0;
String helperLine = "";

void drawCover() {
  if (!musicShowing) return;
  if (haveCover) {
    tft.setSwapBytes(true);
    tft.pushImage(12, 20, COVER, COVER, cover);
    tft.setSwapBytes(false);
  } else {
    // No cover yet: a colorful gradient with a music note
    for (int y = 0; y < COVER; y++) {
      tft.drawFastHLine(12, 20 + y, COVER, rgb(140 - y, 40 + y / 2, 160 + y / 2));
    }
    tft.fillCircle(56, 104, 11, TEXT);
    tft.fillCircle(94, 96, 11, TEXT);
    tft.fillRect(62, 52, 5, 52, TEXT);
    tft.fillRect(100, 44, 5, 52, TEXT);
    for (int i = 0; i < 12; i++) tft.drawLine(62, 52 + i, 104, 44 + i, TEXT);
  }
}

// Draws text, scrolling it sideways if it doesn't fit
void scrollText(const String &text, int y, int font, uint16_t color, unsigned long now) {
  musicInfo.setTextColor(color);
  int width = musicInfo.textWidth(text, font);
  int room = musicInfo.width();
  if (width <= room) {
    musicInfo.drawString(text, 0, y, font);
    return;
  }
  int loopWidth = width + 40;                          // gap before it repeats
  long step = (now / 30) % (loopWidth + 60);           // 60 steps of pause
  int offset = step < 60 ? 0 : step - 60;
  musicInfo.drawString(text, -offset, y, font);
  musicInfo.drawString(text, loopWidth - offset, y, font);
}

String clockText(long seconds) {
  String s = String(seconds / 60) + ":";
  if (seconds % 60 < 10) s += "0";
  return s + String(seconds % 60);
}

void drawInfo(unsigned long now) {
  musicInfo.fillSprite(BACK);
  scrollText(title, 12, 4, TEXT, now);
  scrollText(artist, 48, 2, DIM, now);
  if (playing) {
    // Little bouncing bars. Just decoration, not the real sound.
    for (int i = 0; i < 5; i++) {
      int h = 5 + (int)(9 * (1 + sin(now / (130.0 + i * 37) + i)));
      musicInfo.fillRect(i * 9, 112 - h, 6, h, ACCENT);
    }
  } else {
    musicInfo.setTextColor(DIM);
    musicInfo.drawString("Paused", 0, 96, 2);
  }
  musicInfo.pushSprite(144, 20);
}

void drawBottom(unsigned long now) {
  long at = position;
  if (playing) at += (now - positionTime) / 1000;
  if (at > songLength) at = songLength;

  musicBottom.fillSprite(BACK);
  int full = 296;
  int filled = songLength > 0 ? (int)(full * at / songLength) : 0;
  musicBottom.fillRect(12, 8, full, 6, rgb(60, 60, 60));
  musicBottom.fillRect(12, 8, filled, 6, ACCENT);
  musicBottom.fillCircle(12 + filled, 11, 6, TEXT);

  musicBottom.setTextColor(DIM);
  musicBottom.drawString(clockText(at), 12, 22, 2);
  String length = clockText(songLength);
  musicBottom.drawString(length, 308 - musicBottom.textWidth(length, 2), 22, 2);
  musicBottom.drawString(status, 160 - musicBottom.textWidth(status, 2) / 2, 22, 2);

  // Button symbols, left to right: back, play/pause, skip
  musicBottom.fillRect(48, 56, 3, 18, TEXT);
  musicBottom.fillTriangle(66, 56, 66, 74, 52, 65, TEXT);
  if (playing) {
    musicBottom.fillRect(153, 56, 5, 18, TEXT);
    musicBottom.fillRect(162, 56, 5, 18, TEXT);
  } else {
    musicBottom.fillTriangle(153, 55, 153, 75, 170, 65, TEXT);
  }
  musicBottom.fillTriangle(254, 56, 254, 74, 268, 65, TEXT);
  musicBottom.fillRect(269, 56, 3, 18, TEXT);

  musicBottom.pushSprite(0, 150);
}

// The helper sends one instruction per line:
//   HELLO   T:title   A:artist   S:status   P:position,length,playing
//   NOART   ART (followed by the picture itself)
void handleLine(unsigned long now) {
  String &line = helperLine;
  lastHeard = now;
  if (line == "HELLO") {
    Serial.println("wio-music");
    helperConnected = true;
    status = "";
  } else if (line.startsWith("T:")) {
    title = line.substring(2);
  } else if (line.startsWith("A:")) {
    artist = line.substring(2);
  } else if (line.startsWith("S:")) {
    status = line.substring(2);
  } else if (line.startsWith("P:")) {
    int c1 = line.indexOf(',');
    int c2 = line.indexOf(',', c1 + 1);
    if (c1 > 0 && c2 > 0) {
      position = line.substring(2, c1).toInt();
      songLength = line.substring(c1 + 1, c2).toInt();
      playing = line.substring(c2 + 1).toInt() == 1;
      positionTime = now;
    }
  } else if (line == "NOART") {
    haveCover = false;
    drawCover();
  } else if (line == "ART") {
    haveCover = Serial.readBytes((char *)cover, sizeof(cover)) == sizeof(cover);
    drawCover();
    lastHeard = millis();
  }
}

// Runs in every mode, so the Mac helper always gets answers
void musicBackground() {
  while (Serial.available()) {
    char c = Serial.read();
    if (c == '\n') {
      handleLine(millis());
      helperLine = "";
    } else if (helperLine.length() < 200) {
      helperLine += c;
    }
  }
  if (helperConnected && millis() - lastHeard > 8000) {
    helperConnected = false;
    playing = false;
    status = "Mac helper stopped";
  }
}

// ---------- The mode itself ----------
void musicEnter() {
  musicShowing = true;
  // The sprites are made only while Music is on screen, to save memory
  musicInfo.setColorDepth(8);
  musicInfo.createSprite(168, 120);
  musicBottom.setColorDepth(8);
  musicBottom.createSprite(320, 90);
  drawCover();
}

void musicLeave() {
  musicShowing = false;
  musicInfo.deleteSprite();
  musicBottom.deleteSprite();
}

void musicUpdate(unsigned long now) {
  drawInfo(now);
  drawBottom(now);
}

void musicPress(Button b) {
  if (helperConnected) {
    if (b == LEFT_BUTTON) Serial.println("back");
    if (b == MIDDLE_BUTTON) Serial.println("play");
    if (b == RIGHT_BUTTON) Serial.println("skip");
  } else if (b == MIDDLE_BUTTON) {     // lets you try it in demo mode
    unsigned long now = millis();
    if (playing) position += (now - positionTime) / 1000;
    positionTime = now;
    playing = !playing;
  }
}
