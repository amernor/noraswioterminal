// Startup art: a pigeon that bobs its head as it struts. The number in [][7] is how many
// lines each frame has.
#pragma once
#include "bootart.h"

const char *const PIGEON_FRAMES[][7] = {
  {                                    // 0: head forward, legs apart
    "          __  ",
    "         / o\\>",
    "        /   | ",
    "    ___/    / ",
    "   / \\\\\\   /  ",
    "  /_\\_____/   ",
    "      / \\     ",
  },
  {                                    // 1: head back, legs passing
    "         __   ",
    "        / o\\> ",
    "        |  |  ",
    "    ___/   |  ",
    "   / \\\\\\   /  ",
    "  /_\\_____/   ",
    "      |/      ",
  },
  {                                    // 2: head forward, legs passing
    "          __  ",
    "         / o\\>",
    "        /   | ",
    "    ___/    / ",
    "   / \\\\\\   /  ",
    "  /_\\_____/   ",
    "      \\|      ",
  },
  {                                    // 3: head back, legs apart
    "         __   ",
    "        / o\\> ",
    "        |  |  ",
    "    ___/   |  ",
    "   / \\\\\\   /  ",
    "  /_\\_____/   ",
    "      \\ /     ",
  },
};

// Which frame to show at each step
const int PIGEON_ORDER[] = { 0, 1, 2, 3 };

const BootArt PIGEON = makeArt("pigeon", PIGEON_FRAMES, PIGEON_ORDER,
  2,          // size: 1 = 6x8 pixels per letter, 2 = 12x16, 3 = 18x24
  180,        // time per frame, in ms
  45,         // walking speed, in pixels per second
  0xFFFF);    // color: white
