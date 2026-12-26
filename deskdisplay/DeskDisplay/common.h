// Things every mode shares: the screen and buttons. Colors and fonts are in theme.h.
#pragma once
#include "TFT_eSPI.h"
#include "theme.h"

TFT_eSPI tft;

// ---------- Things to play with ----------
// Same order as the music sketch. If left and right feel swapped, swap A and C.
const int LEFT_PIN   = WIO_KEY_A;
const int MIDDLE_PIN = WIO_KEY_B;
const int RIGHT_PIN  = WIO_KEY_C;
// -----------------------------------------

enum Button { LEFT_BUTTON, MIDDLE_BUTTON, RIGHT_BUTTON };


// 0-255 red, green, blue to the screen's 16-bit color format
uint16_t rgb(int r, int g, int b) {
  return ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3);
}

// Notes for debugging, sent over USB. Lines start with "#" so the Mac music helper ignores them.
void note(const String &text) {
  Serial.println("# " + String(millis() / 1000.0, 1) + "s " + text);
}

// Clears everything below the top bar
void clearScreen() {
  tft.fillRect(0, TOP, 320, 240 - TOP, BACK);
}
