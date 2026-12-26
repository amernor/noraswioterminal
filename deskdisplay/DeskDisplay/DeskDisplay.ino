// DeskDisplay: Nora's desk display. One program, several modes.
// Joystick left/right switches modes. The 3 top buttons belong to the mode on screen.
//
// Each mode lives in its own tab and has the same four parts:
//   enter  - draw it when you switch to it
//   leave  - tidy up when you switch away
//   update - runs over and over while it's on screen
//   press  - a top button was pressed
// To add a mode: make a new tab like clock.h, include it below, and add it to the list.

#include "common.h"
#include "network.h"
#include "clock.h"
#include "music.h"
#include "system.h"

struct Mode {
  const char *name;
  void (*enter)();
  void (*leave)();
  void (*update)(unsigned long now);
  void (*press)(Button b);
};

// The first one is shown at power-on
Mode modes[] = {
  { "Clock", clockEnter,      clockLeave,      clockUpdate,      clockPress },
  { "Music", musicEnter,      musicLeave,      musicUpdate,      musicPress },
  { "System", systemEnter,    systemLeave,     systemUpdate,     systemPress },
};
const int MODE_COUNT = sizeof(modes) / sizeof(modes[0]);
int current = 0;

// Mode name on the left, a dot for each mode in the middle, Wi-Fi signal on the right
void drawTopBar() {
  tft.fillRect(0, 0, 320, TOP, BAR);
  tft.setTextColor(TEXT, BAR);
  tft.drawString(modes[current].name, 8, 2, 2);

  int firstDot = 160 - (MODE_COUNT - 1) * 6;
  for (int i = 0; i < MODE_COUNT; i++) {
    tft.fillCircle(firstDot + i * 12, TOP / 2, 3, i == current ? TEXT : rgb(80, 80, 80));
  }

  for (int i = 0; i < 3; i++) {
    int h = 4 + i * 4;
    tft.fillRect(292 + i * 6, 16 - h, 4, h, i < wifiBars ? TEXT : rgb(80, 80, 80));
  }
  if (!wifiConnected) tft.drawLine(290, 4, 308, 16, TFT_RED);
}

void switchTo(int next) {
  modes[current].leave();
  current = next;
  clearScreen();
  drawTopBar();
  modes[current].enter();
}

// True only at the moment a button goes down, not while it's held
bool justPressed(int pin, bool &wasDown) {
  bool down = digitalRead(pin) == LOW;   // buttons read LOW when pressed
  bool pressed = down && !wasDown;
  wasDown = down;
  return pressed;
}

void setup() {
  Serial.begin(115200);
  Serial.setTimeout(2000);
  int pins[] = { LEFT_PIN, MIDDLE_PIN, RIGHT_PIN, WIO_5S_LEFT, WIO_5S_RIGHT };
  for (int pin : pins) pinMode(pin, INPUT_PULLUP);

  tft.begin();
  tft.setRotation(3);
  tft.fillScreen(BACK);
  positionTime = millis();

  drawTopBar();
  modes[current].enter();
  networkStart();                        // may pause the screen for a few seconds
}

void loop() {
  static bool leftDown, middleDown, rightDown, joyLeftDown, joyRightDown;
  unsigned long now = millis();

  networkCheck(now);
  if (wifiChanged) {
    drawTopBar();
    wifiChanged = false;
  }
  clockBackground(now);
  musicBackground();
  systemBackground(now);

  if (justPressed(WIO_5S_LEFT, joyLeftDown))  switchTo((current + MODE_COUNT - 1) % MODE_COUNT);
  if (justPressed(WIO_5S_RIGHT, joyRightDown)) switchTo((current + 1) % MODE_COUNT);

  if (justPressed(LEFT_PIN, leftDown))     modes[current].press(LEFT_BUTTON);
  if (justPressed(MIDDLE_PIN, middleDown)) modes[current].press(MIDDLE_BUTTON);
  if (justPressed(RIGHT_PIN, rightDown))   modes[current].press(RIGHT_BUTTON);

  modes[current].update(now);
  delay(10);
}
