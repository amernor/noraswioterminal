// The startup animations, and which one to show. Edit freely!
//
// To add one:
//   1. Copy art_cat.h to art_<name>.h, then change the names and the drawing in it.
//   2. Add its #include and its name to the list at the bottom of this file.
//
// Frames are plain text in a fixed-width font. Keep every line the same length, up to 26
// letters at size 2, and remember that a backslash is written \\ inside quotes.
// The frames play in order, over and over, while the art walks right, so draw it facing right.
// Up to 10 lines fit above "loading..." at size 2, but taller art needs more memory:
// about 5 KB a line.
#pragma once
#include <Arduino.h>

// ---------- Pick the startup art ----------
// "cat", "pigeon", or "random" for a different one each time it starts
const char *BOOT_ART = "cat";
// ------------------------------------------

struct BootArt {
  const char *name;
  const char *const *text;   // every line of every frame, one after another
  int lines;                 // lines in a frame
  const int *order;          // which frame to show at each step
  int steps;
  int size;
  int frameMs;
  int walkSpeed;
  uint16_t color;
};

// Counts the lines and steps, so the art files don't have to
template <int FRAMES, int LINES, int STEPS>
BootArt makeArt(const char *name, const char *const (&frames)[FRAMES][LINES], const int (&order)[STEPS],
                int size, int frameMs, int walkSpeed, uint16_t color) {
  return { name, &frames[0][0], LINES, order, STEPS, size, frameMs, walkSpeed, color };
}

#include "art_cat.h"
#include "art_pigeon.h"

// Every art that can be picked. The first is used if BOOT_ART doesn't match any name.
const BootArt *const ARTS[] = { &CAT, &PIGEON };
const int ART_COUNT = sizeof(ARTS) / sizeof(ARTS[0]);

const BootArt *pickBootArt() {
  if (strcmp(BOOT_ART, "random") == 0) {
    // The Wio starts the same way every time, so use microphone noise to vary the pick
    unsigned long seed = micros();
    for (int i = 0; i < 32; i++) seed = seed * 31 + analogRead(WIO_MIC);
    randomSeed(seed);
    return ARTS[random(ART_COUNT)];
  }
  for (int i = 0; i < ART_COUNT; i++) {
    if (strcmp(BOOT_ART, ARTS[i]->name) == 0) return ARTS[i];
  }
  return ARTS[0];
}
