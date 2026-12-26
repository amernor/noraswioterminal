// The startup animation: a cat walking across the screen. Edit freely!
//
// Each frame is FRAME_LINES lines of plain text in a fixed-width font. Keep every line of a
// frame the same length, and remember that a backslash is written \\ inside quotes.
// The frames play in the order of FRAME_ORDER, over and over, while the cat walks right.
#pragma once

const int FRAME_LINES = 4;
const int FRAME_COUNT = 3;

const char *FRAMES[FRAME_COUNT][FRAME_LINES] = {
  {                                    // 0: legs apart
    " ~      /\\_/\\ ",
    "  \\____( o.o )",
    "  /          /",
    "   / \\   / \\  ",
  },
  {                                    // 1: legs together
    "  ~     /\\_/\\ ",
    "  \\____( o.o )",
    "  /          /",
    "    \\ /   \\ / ",
  },
  {                                    // 2: blink
    " ~      /\\_/\\ ",
    "  \\____( -.- )",
    "  /          /",
    "   / \\   / \\  ",
  },
};

// Which frame to show at each step (it blinks now and then)
const int FRAME_ORDER[] = { 0, 1, 0, 1, 0, 1, 2, 1, 0, 1, 0, 1 };

const int ART_SIZE       = 2;          // 1 = 6x8 pixels per letter, 2 = 12x16, 3 = 18x24
const int FRAME_MS       = 180;        // time per frame
const int WALK_PX_PER_S  = 45;         // walking speed
const uint16_t ART_COLOR = 0xFFFF;     // white
