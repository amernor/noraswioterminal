// System mode: a settings-style page with stats about the program and connections.
// Updates once a second. Left button: reconnect Wi-Fi.
// (No room for a hint on screen, so it lives here.)
#pragma once
#include <malloc.h>
#include <erpc/erpc_port.h>
#include "common.h"
#include "network.h"
#include "clock.h"
#include "music.h"
#include "texts.h"

// Set by the linker: where the program ends in storage
extern uint32_t __etext, __data_start__, __data_end__;

const long PROGRAM_SPACE = 507904;     // 512 KB minus the 16 KB the bootloader uses
long lowestFree = 1L << 30;           // set properly on the first loop
unsigned long loopCount = 0, loopsPerSecond = 0, loopCountStart = 0;
String chipFirmware = "";
unsigned long systemDrawn = 0;

long programUsed() {
  long code = (long)&__etext - 0x4000;
  long data = (long)&__data_end__ - (long)&__data_start__;
  return code + data;
}

// Free RAM. The Wi-Fi library runs a small task system (FreeRTOS) that gets its own
// fixed 48 KB box of memory, and this program runs inside it. So there are two numbers:
//   freeMemory() - the main pool: the gap above the heap, plus freed space inside it
//   freeTaskMemory() - what's left in the task system's 48 KB box
extern char __StackLimit;
extern "C" size_t xPortGetFreeHeapSize(void);
extern "C" size_t xPortGetMinimumEverFreeHeapSize(void);
const long TASK_TOTAL = 48 * 1024;

long freeMemory() {
  return ((char *)&__StackLimit - (char *)sbrk(0)) + mallinfo().fordblks;
}

long freeTaskMemory() {
  return xPortGetFreeHeapSize();
}

// Runs every loop, in every mode, so "lowest" and loop speed are real
void systemBackground(unsigned long now) {
  long f = freeMemory();
  if (f < lowestFree) lowestFree = f;
  loopCount++;
  if (now - loopCountStart >= 1000) {
    loopsPerSecond = loopCount;
    loopCount = 0;
    loopCountStart = now;
  }
}

String kb(long bytes) {
  return String((bytes + 512) / 1024) + " KB";
}

String timeAgo(unsigned long ms) {
  unsigned long s = ms / 1000;
  if (s < 60) return String(s) + " sec ago";
  if (s < 3600) return String(s / 60) + " min ago";
  return String(s / 3600) + " hr " + String((s / 60) % 60) + " min ago";
}

String uptime() {
  unsigned long s = millis() / 1000;
  String text = "";
  if (s >= 86400) text += String(s / 86400) + "d ";
  text += String((s / 3600) % 24) + "h ";
  text += String((s / 60) % 60) + "m ";
  return text + String(s % 60) + "s";
}

// ---- Drawing ----
const int VALUE_X = 120;
const int LINE = 15;
const int FIRST = TOP + 4;
// Row numbers on the page
enum { HEAD_PROGRAM, SPACE, MEMORY, TASK_MEMORY, UPLOADED, RUNNING, SPEED,
       HEAD_CONNECTIONS, WIFI_NAME_ROW, IP_ROW, CHIP_ROW, CLOCK_ROW, SPOTIFY_ROW, TEXTS_ROW };

int rowY(int row) { return FIRST + row * LINE; }

void drawLabel(int row, const char *label) {
  tft.setTextColor(DIM, BACK);
  tft.drawString(label, 12, rowY(row), 2);
}

void drawValue(int row, const String &value, uint16_t color = TEXT) {
  tft.setTextColor(color, BACK);
  tft.setTextPadding(320 - VALUE_X);   // wipes old text without flicker
  tft.drawString(value, VALUE_X, rowY(row), 2);
  tft.setTextPadding(0);
}

void systemDrawLabels() {
  tft.setTextColor(ACCENT, BACK);
  tft.drawString("PROGRAM", 12, rowY(HEAD_PROGRAM), 2);
  tft.drawString("CONNECTIONS", 12, rowY(HEAD_CONNECTIONS), 2);
  drawLabel(SPACE, "Program space");
  drawLabel(MEMORY, "Free memory");
  drawLabel(TASK_MEMORY, "Task memory");
  drawLabel(UPLOADED, "Uploaded");
  drawLabel(RUNNING, "Running for");
  drawLabel(SPEED, "Loop speed");
  drawLabel(WIFI_NAME_ROW, "Wi-Fi");
  drawLabel(IP_ROW, "IP address");
  drawLabel(CHIP_ROW, "Wi-Fi chip");
  drawLabel(CLOCK_ROW, "Clock synced");
  drawLabel(SPOTIFY_ROW, "Spotify");
  drawLabel(TEXTS_ROW, "Texts server");
}

void systemDrawValues() {
  long used = programUsed();
  drawValue(SPACE, kb(used) + " of " + kb(PROGRAM_SPACE) + " (" + String(used * 100 / PROGRAM_SPACE) + "%)");
  drawValue(MEMORY, kb(freeMemory()) + " free, lowest " + kb(lowestFree));
  drawValue(TASK_MEMORY, kb(freeTaskMemory()) + " of " + kb(TASK_TOTAL) + " free, lowest " +
            kb(xPortGetMinimumEverFreeHeapSize()));
  drawValue(UPLOADED, String(__DATE__) + "  " + String(__TIME__).substring(0, 5));
  drawValue(RUNNING, uptime());
  drawValue(SPEED, String(loopsPerSecond) + " per second");

  if (wifiConnected) {
    drawValue(WIFI_NAME_ROW, String(WIFI_NAME) + ", " + String(WiFi.RSSI()) + " dB", ACCENT);
    drawValue(IP_ROW, WiFi.localIP().toString());
  } else {
    drawValue(WIFI_NAME_ROW, String(WIFI_NAME) + ", not connected", TFT_RED);
    drawValue(IP_ROW, "-");
  }
  drawValue(CHIP_ROW, "firmware " + chipFirmware);
  drawValue(CLOCK_ROW, timeKnown ? timeAgo(millis() - syncedAt) : "not yet");
  if (spotifyState == "signin") drawValue(SPOTIFY_ROW, "sign in again", TFT_RED);
  else if (signInDays < 0) drawValue(SPOTIFY_ROW, "not checked yet", DIM);
  else drawValue(SPOTIFY_ROW, spotifyState + ", sign-in good for " + String(signInDays) + " days",
                 signInDays < 14 ? TFT_YELLOW : ACCENT);
  if (serverProblem == "") drawValue(TEXTS_ROW, "answered " + timeAgo(millis() - lastAnswer), ACCENT);
  else drawValue(TEXTS_ROW, serverProblem, TFT_RED);
}

// ---------- The mode itself ----------
void systemEnter() {
  if (chipFirmware == "") {            // ask the Wi-Fi chip once
    char *version = rpc_system_version();
    chipFirmware = String(version);
    erpc_free(version);
  }
  systemDrawLabels();
  systemDrawValues();
  systemDrawn = millis();
}

void systemLeave() {}

void systemUpdate(unsigned long now) {
  if (now - systemDrawn >= 1000) {
    systemDrawValues();
    systemDrawn = now;
  }
}

void systemPress(Button b) {
  if (b == LEFT_BUTTON) {
    drawValue(WIFI_NAME_ROW, "reconnecting...", TFT_YELLOW);
    networkStart();
    systemDrawn = millis();
  }
}
