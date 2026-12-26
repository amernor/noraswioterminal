// Startup screen: the cat from bootart.h walks across above "loading..." while Wi-Fi, the
// clock, the server and Spotify get ready. When all are ready (but never before BOOT_MIN_MS),
// or after BOOT_MAX_MS whatever happens, DeskDisplay.ino opens Home. Home shows anything
// that didn't work.
//
// Connecting holds up the main program for seconds at a time, so a small separate task
// (the Wio runs FreeRTOS for its Wi-Fi library) draws the cat meanwhile. Only that task
// draws during startup, so the two never use the screen at once.
#pragma once
#include <Seeed_Arduino_FreeRTOS.h>
#include "common.h"
#include "network.h"
#include "clock.h"
#include "serverlink.h"
#include "music.h"
#include "bootart.h"

// ---------- Things to play with ----------
const unsigned long BOOT_MIN_MS = 2500;  // show the cat at least this long
const unsigned long BOOT_MAX_MS = 20000; // go to Home after this, ready or not
const char *LOADING_TEXT = "loading";    // dots are added after it, one at a time
const int ART_Y = 80;                    // top of the cat
const int LOADING_Y = 180;               // the loading line
// -----------------------------------------

bool booting = true;
unsigned long bootStart = 0;
int frameStep = 0;

TFT_eSprite bootArt = TFT_eSprite(&tft);   // the cat is drawn here first, so it doesn't flicker
const int ART_HEIGHT = FRAME_LINES * 8 * ART_SIZE;
const int ART_WIDTH = 14 * 6 * ART_SIZE;     // about one frame line wide

bool bootReady() {
  return wifiConnected && timeKnown && lastAnswer > 0 && spotifyState != "not checked";
}

// ---- The cat task: drawing ----
int shownDots = -1;

void drawLoading(unsigned long now) {
  int dots = (now - bootStart) / 400 % 4;  // 0 to 3 dots, changing every 0.4 s
  if (dots == shownDots) return;
  shownDots = dots;
  // Placed as if all 3 dots were there, so the word doesn't jump around
  String full = String(LOADING_TEXT) + "...";
  int x = 160 - tft.textWidth(full, FONT_SMALL) / 2;
  tft.setTextColor(DIM, BACK);
  tft.setTextPadding(tft.textWidth(full, FONT_SMALL));
  String text = LOADING_TEXT;
  for (int i = 0; i < dots; i++) text += ".";
  tft.drawString(text, x, LOADING_Y, FONT_SMALL);
  tft.setTextPadding(0);
}

void drawBootFrame(unsigned long now) {
  int frame = FRAME_ORDER[frameStep % (sizeof(FRAME_ORDER) / sizeof(FRAME_ORDER[0]))];
  // Walk from just off the left edge to just off the right, then start again
  long travel = 320 + ART_WIDTH;
  int x = (int)(((now - bootStart) * WALK_PX_PER_S / 1000) % travel) - ART_WIDTH;

  bootArt.fillSprite(BACK);
  bootArt.setTextFont(1);
  bootArt.setTextSize(ART_SIZE);
  bootArt.setTextColor(ART_COLOR, BACK);
  for (int line = 0; line < FRAME_LINES; line++) {
    bootArt.drawString(FRAMES[frame][line], x, line * 8 * ART_SIZE);
  }
  bootArt.pushSprite(0, ART_Y);
}

volatile bool catTaskRunning = false;
volatile bool catTaskStop = false;

void catTask(void *) {
  unsigned long lastFrame = 0;
  while (!catTaskStop) {
    unsigned long now = millis();
    if (now - lastFrame >= (unsigned long)FRAME_MS) {
      lastFrame = now;
      frameStep++;
      drawBootFrame(now);
    }
    drawLoading(now);
    vTaskDelay(pdMS_TO_TICKS(20));
  }
  catTaskRunning = false;
  vTaskDelete(NULL);
}

// ---- Called from DeskDisplay.ino ----
void bootBegin() {
  bootStart = millis();
  tft.fillScreen(BACK);
  bootArt.setColorDepth(8);
  bootArt.createSprite(320, ART_HEIGHT);
  drawBootFrame(bootStart);
  drawLoading(bootStart);
  coversAllowed = false;                 // the album cover waits for Home: saves time and memory
  catTaskStop = false;
  catTaskRunning = true;
  // Same priority as the main program, so they take turns. 1024 words = 4 KB of stack.
  if (xTaskCreate(catTask, "cat", 1024, NULL, configMAX_PRIORITIES - 2, NULL) != pdPASS) {
    catTaskRunning = false;
    note("boot: couldn't start the cat task");
  }
}

// Main program, every loop during startup. Returns true when it's time to open Home.
bool bootUpdate(unsigned long now) {
  unsigned long shown = now - bootStart;
  return (bootReady() && shown >= BOOT_MIN_MS) || shown >= BOOT_MAX_MS;
}

void bootEnd() {
  catTaskStop = true;
  while (catTaskRunning) delay(5);       // let the cat task finish its last drawing
  booting = false;
  bootArt.deleteSprite();
  coversAllowed = true;
  musicCheckNow = true;                  // fetch the cover now that Home is up
  note("boot: done in " + String((millis() - bootStart) / 1000.0, 1) + " s, " + String(frameStep) +
       " cat frames" + (bootReady() ? "" : " (not everything ready)"));
}
