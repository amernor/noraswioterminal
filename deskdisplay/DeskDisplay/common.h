// Things every mode shares: the screen, colors and buttons.
#pragma once
#include "TFT_eSPI.h"

TFT_eSPI tft;

// ---------- Things to play with ----------
const uint16_t ACCENT = TFT_GREEN;     // progress bar, playing symbol
const uint16_t BACK   = TFT_BLACK;
const uint16_t TEXT   = TFT_WHITE;
const uint16_t DIM    = 0x9CD3;        // light gray
const uint16_t BAR    = 0x18E3;        // top bar background, dark gray

// Same order as the music sketch. If left and right feel swapped, swap A and C.
const int LEFT_PIN   = WIO_KEY_A;
const int MIDDLE_PIN = WIO_KEY_B;
const int RIGHT_PIN  = WIO_KEY_C;
// -----------------------------------------

enum Button { LEFT_BUTTON, MIDDLE_BUTTON, RIGHT_BUTTON };

const int TOP = 20;                    // height of the top bar; modes draw below it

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
