// The look of everything: colors, fonts and spacing, in one place for redesigning.
// Screens use these names instead of raw colors, so changing one here changes it everywhere.
#pragma once
#include "TFT_eSPI.h"

// ---------- Colors ----------
const uint16_t BACK   = TFT_BLACK;     // background
const uint16_t TEXT   = TFT_WHITE;     // main text
const uint16_t DIM    = 0x9CD3;        // secondary text, light gray
const uint16_t FAINT  = 0x528A;        // empty bars and dots, dark gray
const uint16_t BAR    = 0x18E3;        // top bar background, dark gray
const uint16_t ACCENT = TFT_GREEN;     // progress bars, "playing", things that are OK
const uint16_t WARN   = TFT_YELLOW;    // things that need attention soon
const uint16_t BAD    = TFT_RED;       // things that are broken
const uint16_t TILE   = 0x10A2;        // Home tile background, very dark gray
const uint16_t SELECT = TFT_GREEN;     // outline of the selected Home tile

// ---------- Fonts (built into the screen library) ----------
// 1: tiny fixed-width (6x8)   2: small (16 px)   4: medium (26 px)
// 6: large digits (48 px)     7: 7-segment digits (48 px)   8: huge digits (75 px)
const int FONT_SMALL  = 2;
const int FONT_MEDIUM = 4;
const int FONT_HUGE   = 8;

// ---------- Spacing ----------
const int TOP    = 20;                 // height of the top bar; screens draw below it
const int MARGIN = 12;                 // space from the screen edge to text
