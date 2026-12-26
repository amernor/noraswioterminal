// WioMusic: Spotify display for the Seeed Wio Terminal.
//
// Shows a made-up song until the helper on your Mac (wio_spotify.py) connects,
// then shows whatever Spotify is playing. Nothing extra to install:
// the screen library comes with the Wio Terminal board package.

#include "TFT_eSPI.h"

// ---------- Things to play with ----------
const uint16_t ACCENT = TFT_GREEN;     // progress bar and playing symbol
const uint16_t BACK   = TFT_BLACK;
const uint16_t TEXT   = TFT_WHITE;
const uint16_t DIM    = 0x9CD3;        // light gray
// If "back" and "skip" feel swapped, swap these two.
const int BACK_BUTTON = WIO_KEY_A;     // left
const int SKIP_BUTTON = WIO_KEY_C;     // right
const int PLAY_BUTTON = WIO_KEY_B;     // middle
// -----------------------------------------

const int ART = 120;                   // album cover is 120 x 120
uint16_t art[ART * ART];
bool haveArt = false;

TFT_eSPI tft;
TFT_eSprite info = TFT_eSprite(&tft);    // song title and artist
TFT_eSprite bottom = TFT_eSprite(&tft);  // progress bar and button labels

String title  = "My first Wio song";
String artist = "The Test Screens";
String status = "Demo: start the Mac helper";
long songLength = 180;                 // seconds
long position = 42;                    // seconds, at the moment below
unsigned long positionTime = 0;
bool playing = true;

bool connected = false;
unsigned long lastHeard = 0;
String line = "";

// 0xRRGGBB style color to the screen's 16-bit format
uint16_t rgb(int r, int g, int b) {
  return ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3);
}

void drawArt() {
  if (haveArt) {
    tft.setSwapBytes(true);
    tft.pushImage(12, 20, ART, ART, art);
    tft.setSwapBytes(false);
  } else {
    // No cover yet: a colorful gradient with a music note
    for (int y = 0; y < ART; y++) {
      tft.drawFastHLine(12, 20 + y, ART, rgb(140 - y, 40 + y / 2, 160 + y / 2));
    }
    tft.fillCircle(56, 104, 11, TEXT);
    tft.fillCircle(94, 96, 11, TEXT);
    tft.fillRect(62, 52, 5, 52, TEXT);
    tft.fillRect(100, 44, 5, 52, TEXT);
    for (int i = 0; i < 12; i++) tft.drawLine(62, 52 + i, 104, 44 + i, TEXT);
  }
}

// Draws text, scrolling it sideways if it doesn't fit
void scrollText(const String &text, int y, int font, uint16_t color, unsigned long now) {
  info.setTextColor(color);
  int width = info.textWidth(text, font);
  int room = info.width();
  if (width <= room) {
    info.drawString(text, 0, y, font);
    return;
  }
  int loopWidth = width + 40;                          // gap before it repeats
  long step = (now / 30) % (loopWidth + 60);           // 60 steps of pause
  int offset = step < 60 ? 0 : step - 60;
  info.drawString(text, -offset, y, font);
  info.drawString(text, loopWidth - offset, y, font);
}

String clockText(long seconds) {
  String s = String(seconds / 60) + ":";
  if (seconds % 60 < 10) s += "0";
  return s + String(seconds % 60);
}

void drawInfo(unsigned long now) {
  info.fillSprite(BACK);
  scrollText(title, 12, 4, TEXT, now);
  scrollText(artist, 48, 2, DIM, now);
  if (playing) {
    // Little bouncing bars. Just decoration, not the real sound.
    for (int i = 0; i < 5; i++) {
      int h = 5 + (int)(9 * (1 + sin(now / (130.0 + i * 37) + i)));
      info.fillRect(i * 9, 112 - h, 6, h, ACCENT);
    }
  } else {
    info.setTextColor(DIM);
    info.drawString("Paused", 0, 96, 2);
  }
  info.pushSprite(144, 20);
}

void drawBottom(unsigned long now) {
  long at = position;
  if (playing) at += (now - positionTime) / 1000;
  if (at > songLength) at = songLength;

  bottom.fillSprite(BACK);
  int full = 296;
  int filled = songLength > 0 ? (int)(full * at / songLength) : 0;
  bottom.fillRect(12, 8, full, 6, rgb(60, 60, 60));
  bottom.fillRect(12, 8, filled, 6, ACCENT);
  bottom.fillCircle(12 + filled, 11, 6, TEXT);

  bottom.setTextColor(DIM);
  bottom.drawString(clockText(at), 12, 22, 2);
  String length = clockText(songLength);
  bottom.drawString(length, 308 - bottom.textWidth(length, 2), 22, 2);
  bottom.drawString(status, 160 - bottom.textWidth(status, 2) / 2, 22, 2);

  // Button symbols, left to right: back, play/pause, skip
  bottom.fillRect(48, 56, 3, 18, TEXT);
  bottom.fillTriangle(66, 56, 66, 74, 52, 65, TEXT);
  if (playing) {
    bottom.fillRect(153, 56, 5, 18, TEXT);
    bottom.fillRect(162, 56, 5, 18, TEXT);
  } else {
    bottom.fillTriangle(153, 55, 153, 75, 170, 65, TEXT);
  }
  bottom.fillTriangle(254, 56, 254, 74, 268, 65, TEXT);
  bottom.fillRect(269, 56, 3, 18, TEXT);

  bottom.pushSprite(0, 150);
}

// The helper sends one instruction per line:
//   HELLO   T:title   A:artist   S:status   P:position,length,playing
//   NOART   ART (followed by the picture itself)
void handleLine(unsigned long now) {
  lastHeard = now;
  if (line == "HELLO") {
    Serial.println("wio-music");
    connected = true;
    status = "";
  } else if (line.startsWith("T:")) {
    title = line.substring(2);
  } else if (line.startsWith("A:")) {
    artist = line.substring(2);
  } else if (line.startsWith("S:")) {
    status = line.substring(2);
  } else if (line.startsWith("P:")) {
    int c1 = line.indexOf(',');
    int c2 = line.indexOf(',', c1 + 1);
    if (c1 > 0 && c2 > 0) {
      position = line.substring(2, c1).toInt();
      songLength = line.substring(c1 + 1, c2).toInt();
      playing = line.substring(c2 + 1).toInt() == 1;
      positionTime = now;
    }
  } else if (line == "NOART") {
    haveArt = false;
    drawArt();
  } else if (line == "ART") {
    haveArt = Serial.readBytes((char *)art, sizeof(art)) == sizeof(art);
    drawArt();
    lastHeard = millis();
  }
}

void readHelper() {
  while (Serial.available()) {
    char c = Serial.read();
    if (c == '\n') {
      handleLine(millis());
      line = "";
    } else if (line.length() < 200) {
      line += c;
    }
  }
  if (connected && millis() - lastHeard > 8000) {
    connected = false;
    playing = false;
    status = "Mac helper stopped";
  }
}

void checkButton(int button, const char *command, bool &wasDown) {
  bool down = digitalRead(button) == LOW;   // buttons read LOW when pressed
  if (down && !wasDown) {
    if (connected) {
      Serial.println(command);
    } else if (button == PLAY_BUTTON) {     // lets you try it in demo mode
      unsigned long now = millis();
      if (playing) position += (now - positionTime) / 1000;
      positionTime = now;
      playing = !playing;
    }
  }
  wasDown = down;
}

void setup() {
  Serial.begin(115200);
  Serial.setTimeout(2000);
  pinMode(BACK_BUTTON, INPUT_PULLUP);
  pinMode(PLAY_BUTTON, INPUT_PULLUP);
  pinMode(SKIP_BUTTON, INPUT_PULLUP);

  tft.begin();
  tft.setRotation(3);
  tft.fillScreen(BACK);
  info.setColorDepth(8);
  info.createSprite(168, 120);
  bottom.setColorDepth(8);
  bottom.createSprite(320, 90);
  drawArt();
  positionTime = millis();
}

void loop() {
  static bool backDown = false, playDown = false, skipDown = false;
  readHelper();
  checkButton(BACK_BUTTON, "back", backDown);
  checkButton(PLAY_BUTTON, "play", playDown);
  checkButton(SKIP_BUTTON, "skip", skipDown);
  drawInfo(millis());
  drawBottom(millis());
  delay(10);
}
