// Startup art: a cat. The number in [][4] is how many lines each frame has.
#pragma once
#include "bootart.h"

const char *const CAT_FRAMES[][4] = {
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
const int CAT_ORDER[] = { 0, 1, 0, 1, 0, 1, 2, 1, 0, 1, 0, 1 };

const BootArt CAT = makeArt("cat", CAT_FRAMES, CAT_ORDER,
  2,          // size: 1 = 6x8 pixels per letter, 2 = 12x16, 3 = 18x24
  180,        // time per frame, in ms
  45,         // walking speed, in pixels per second
  0xFFFF);    // color: white
