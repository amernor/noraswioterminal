// DeskDisplay: Nora's desk display. One program, several modes.
//
// Power-on: the startup animation (boot.h) plays while everything connects, then Home.
// Home: joystick moves between the 4 tiles, pressing the joystick opens one.
// Other modes: joystick left/right switches modes, pressing the joystick goes back to Home.
// The 3 top buttons belong to the mode on screen. Colors and fonts live in theme.h.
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
#include "texts.h"
#include "home.h"
#include "boot.h"

struct Mode {
  const char *name;
  void (*enter)();
  void (*leave)();
  void (*update)(unsigned long now);
  void (*press)(Button b);
};

// The first one is shown after the startup animation
Mode modes[] = {
  { "Home",   homeEnter,   homeLeave,   homeUpdate,   homePress },
  { "Clock",  clockEnter,  clockLeave,  clockUpdate,  clockPress },
  { "Music",  musicEnter,  musicLeave,  musicUpdate,  musicPress },
  { "System", systemEnter, systemLeave, systemUpdate, systemPress },
};
const int MODE_COUNT = sizeof(modes) / sizeof(modes[0]);
enum { HOME_MODE, CLOCK_MODE, MUSIC_MODE, SYSTEM_MODE };
int current = HOME_MODE;

// Mode name on the left, a dot for each mode in the middle, Wi-Fi signal on the right
void drawTopBar() {
  tft.fillRect(0, 0, 320, TOP, BAR);
  tft.setTextColor(TEXT, BAR);
  tft.drawString(textShowing ? "Text" : modes[current].name, 8, 2, FONT_SMALL);

  int firstDot = 160 - (MODE_COUNT - 1) * 6;
  for (int i = 0; i < MODE_COUNT; i++) {
    tft.fillCircle(firstDot + i * 12, TOP / 2, 3, i == current ? TEXT : FAINT);
  }

  for (int i = 0; i < 3; i++) {
    int h = 4 + i * 4;
    tft.fillRect(292 + i * 6, 16 - h, 4, h, i < wifiBars ? TEXT : FAINT);
  }
  if (!wifiConnected) tft.drawLine(290, 4, 308, 16, BAD);
}

void switchTo(int next) {
  modes[current].leave();
  current = next;
  clearScreen();
  drawTopBar();
  modes[current].enter();
}

// A text takes over the screen until a button closes it
void startText(bool withBeep) {
  if (!textShowing) modes[current].leave();
  textStart(withBeep);
  drawTopBar();
}

// Pressing the joystick on Home opens the selected tile
void openTile() {
  if (selectedTile == TIME_TILE) switchTo(CLOCK_MODE);
  else if (selectedTile == MUSIC_TILE) switchTo(MUSIC_MODE);
  else if (selectedTile == SETTINGS_TILE) switchTo(SYSTEM_MODE);
  else if (haveText) {                 // Texts: show the last one again, quietly
    messageRevealed = false;
    startText(false);
  }
}

void press(Button b) {
  if (!textShowing) {
    modes[current].press(b);
  } else if (textPress(b)) {           // closed: back to the mode underneath
    clearScreen();
    drawTopBar();
    modes[current].enter();
  }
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
  note("starting");
  int pins[] = { LEFT_PIN, MIDDLE_PIN, RIGHT_PIN,
                 WIO_5S_LEFT, WIO_5S_RIGHT, WIO_5S_UP, WIO_5S_DOWN, WIO_5S_PRESS };
  for (int pin : pins) pinMode(pin, INPUT_PULLUP);

  tft.begin();
  tft.setRotation(3);
  positionTime = millis();

  bootBegin();                           // the cat starts walking, then Wi-Fi starts
  note("connecting to Wi-Fi");
  networkStart();                        // holds things up for seconds; the cat keeps walking
  note("setup done");
}

void loop() {
  static bool leftDown, middleDown, rightDown;
  static bool joyLeftDown, joyRightDown, joyUpDown, joyDownDown, joyPressDown;
  unsigned long now = millis();

  networkCheck(now);
  clockBackground(now);
  musicBackground(now);
  systemBackground(now);
  textsBackground(now);

  if (booting) {
    if (bootUpdate(now)) {
      bootEnd();
      tft.fillScreen(BACK);
      drawTopBar();
      modes[current].enter();
      wifiChanged = false;
    }
    delay(10);
    return;                              // texts wait until Home is up
  }

  if (wifiChanged) {
    drawTopBar();
    wifiChanged = false;
  }
  if (textWaiting) startText(true);

  bool joyLeft = justPressed(WIO_5S_LEFT, joyLeftDown);
  bool joyRight = justPressed(WIO_5S_RIGHT, joyRightDown);
  bool joyUp = justPressed(WIO_5S_UP, joyUpDown);
  bool joyDown = justPressed(WIO_5S_DOWN, joyDownDown);
  bool joyPress = justPressed(WIO_5S_PRESS, joyPressDown);
  if (!textShowing) {                    // the joystick does nothing while a text is up
    if (current == HOME_MODE) {
      if (joyLeft)  homeMove(-1, 0);
      if (joyRight) homeMove(1, 0);
      if (joyUp)    homeMove(0, -1);
      if (joyDown)  homeMove(0, 1);
      if (joyPress) openTile();
    } else {
      if (joyLeft)  switchTo((current + MODE_COUNT - 1) % MODE_COUNT);
      if (joyRight) switchTo((current + 1) % MODE_COUNT);
      if (joyPress) switchTo(HOME_MODE);
    }
  }

  if (justPressed(LEFT_PIN, leftDown))     press(LEFT_BUTTON);
  if (justPressed(MIDDLE_PIN, middleDown)) press(MIDDLE_BUTTON);
  if (justPressed(RIGHT_PIN, rightDown))   press(RIGHT_BUTTON);

  if (!textShowing) modes[current].update(now);
  delay(10);
}
