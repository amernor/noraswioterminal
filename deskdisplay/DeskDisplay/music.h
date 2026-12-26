// Music mode: shows what Spotify is playing, over Wi-Fi, with no Mac needed.
// The desk server talks to Spotify (see server/src/spotify.js); the Wio asks the server every
// 3 seconds while Music is on screen, and every 15 seconds otherwise.
// Covers arrive as JPEGs and are shrunk to 120 x 120 here.
#pragma once
#include <TJpg_Decoder.h>
#include "common.h"
#include "network.h"
#include "serverlink.h"

const int COVER = 120;                 // album cover is 120 x 120
uint16_t cover[COVER * COVER];
bool haveCover = false;

TFT_eSprite musicInfo = TFT_eSprite(&tft);    // song title and artist
TFT_eSprite musicBottom = TFT_eSprite(&tft);  // progress bar and button labels
bool musicShowing = false;

String title  = "Spotify";
String artist = "";
String status = "Connecting...";
long songLength = 0;                   // seconds
long position = 0;                     // seconds, at the moment below
unsigned long positionTime = 0;
bool playing = false;

String spotifyState = "not checked";   // playing, paused, idle, signin or error
int signInDays = -1;                   // days until Spotify needs a new sign-in
String coverId = "";
bool coversAllowed = true;             // false during startup: the cover waits for Home
unsigned long lastMusicCheck = 0;
bool musicCheckNow = true;

void drawCover() {
  if (!musicShowing) return;
  if (haveCover) {
    tft.setSwapBytes(true);
    tft.pushImage(12, 20, COVER, COVER, cover);
    tft.setSwapBytes(false);
  } else {
    // No cover yet: a colorful gradient with a music note
    for (int y = 0; y < COVER; y++) {
      tft.drawFastHLine(12, 20 + y, COVER, rgb(140 - y, 40 + y / 2, 160 + y / 2));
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
  musicInfo.setTextColor(color);
  int width = musicInfo.textWidth(text, font);
  int room = musicInfo.width();
  if (width <= room) {
    musicInfo.drawString(text, 0, y, font);
    return;
  }
  int loopWidth = width + 40;                          // gap before it repeats
  long step = (now / 30) % (loopWidth + 60);           // 60 steps of pause
  int offset = step < 60 ? 0 : step - 60;
  musicInfo.drawString(text, -offset, y, font);
  musicInfo.drawString(text, loopWidth - offset, y, font);
}

String clockText(long seconds) {
  String s = String(seconds / 60) + ":";
  if (seconds % 60 < 10) s += "0";
  return s + String(seconds % 60);
}

void drawInfo(unsigned long now) {
  musicInfo.fillSprite(BACK);
  scrollText(title, 12, 4, TEXT, now);
  scrollText(artist, 48, 2, DIM, now);
  if (playing) {
    // Little bouncing bars. Just decoration, not the real sound.
    for (int i = 0; i < 5; i++) {
      int h = 5 + (int)(9 * (1 + sin(now / (130.0 + i * 37) + i)));
      musicInfo.fillRect(i * 9, 112 - h, 6, h, ACCENT);
    }
  } else {
    musicInfo.setTextColor(DIM);
    musicInfo.drawString("Paused", 0, 96, 2);
  }
  musicInfo.pushSprite(144, 20);
}

void drawBottom(unsigned long now) {
  long at = position;
  if (playing) at += (now - positionTime) / 1000;
  if (at > songLength) at = songLength;

  musicBottom.fillSprite(BACK);
  int full = 296;
  int filled = songLength > 0 ? (int)(full * at / songLength) : 0;
  musicBottom.fillRect(12, 8, full, 6, rgb(60, 60, 60));
  musicBottom.fillRect(12, 8, filled, 6, ACCENT);
  musicBottom.fillCircle(12 + filled, 11, 6, TEXT);

  musicBottom.setTextColor(DIM);
  musicBottom.drawString(clockText(at), 12, 22, 2);
  String length = clockText(songLength);
  musicBottom.drawString(length, 308 - musicBottom.textWidth(length, 2), 22, 2);
  musicBottom.drawString(status, 160 - musicBottom.textWidth(status, 2) / 2, 22, 2);

  // Button symbols, left to right: back, play/pause, skip
  musicBottom.fillRect(48, 56, 3, 18, TEXT);
  musicBottom.fillTriangle(66, 56, 66, 74, 52, 65, TEXT);
  if (playing) {
    musicBottom.fillRect(153, 56, 5, 18, TEXT);
    musicBottom.fillRect(162, 56, 5, 18, TEXT);
  } else {
    musicBottom.fillTriangle(153, 55, 153, 75, 170, 65, TEXT);
  }
  musicBottom.fillTriangle(254, 56, 254, 74, 268, 65, TEXT);
  musicBottom.fillRect(269, 56, 3, 18, TEXT);

  musicBottom.pushSprite(0, 150);
}

// The largest single piece of memory malloc could hand out right now
long biggestFreeBlock() {
  long low = 0, high = 120000;
  while (high - low > 512) {
    long mid = (low + high) / 2;
    void *p = malloc(mid);
    if (p) { free(p); low = mid; } else high = mid;
  }
  return low;
}

// The sprites are made only while Music is on screen, to save memory
void makeMusicSprites() {
  musicInfo.setColorDepth(8);
  musicInfo.createSprite(168, 120);
  musicBottom.setColorDepth(8);
  musicBottom.createSprite(320, 90);
}

// ---- Cover art: download the JPEG and shrink it into cover[] ----
int jpegSize = 150;                    // width of the decoded picture, before shrinking to 120

// The decoder hands over the picture in small blocks
bool coverBlock(int16_t x, int16_t y, uint16_t w, uint16_t h, uint16_t *bitmap) {
  for (int j = 0; j < h; j++) {
    int ty = (y + j) * COVER / jpegSize;
    if (ty >= COVER) continue;
    for (int i = 0; i < w; i++) {
      int tx = (x + i) * COVER / jpegSize;
      if (tx < COVER) cover[ty * COVER + tx] = bitmap[j * w + i];
    }
  }
  return true;
}

void downloadCover(const String &id) {
  long length;
  int code = startRequest("GET", "/music/art?id=" + id, length);
  if (code < 0) return;                // try again on the next check
  const long MAX_JPEG = 70000;
  long room = length >= 0 ? length : MAX_JPEG;
  if (room > MAX_JPEG) { dropConnection("cover too big"); coverId = id; return; }
  // While Music is on screen its drawing sprites hold ~49 KB. Free them for the moment.
  bool hadSprites = musicShowing;
  if (hadSprites) {
    musicInfo.deleteSprite();
    musicBottom.deleteSprite();
  }
  uint8_t *jpeg = (uint8_t *)malloc(room);
  if (!jpeg) {
    note("music: not enough memory for a " + String(room / 1024) + " KB cover (biggest free block " +
         String(biggestFreeBlock() / 1024) + " KB)");
    dropConnection("no memory for cover");
    coverId = id;                      // don't keep retrying
    if (hadSprites) makeMusicSprites();
    return;
  }
  long n = readBody(length, jpeg, room);
  if (code == 200 && n > 0) {
    uint16_t w = 0, h = 0;
    TJpgDec.getJpgSize(&w, &h, jpeg, n);
    int scale = 1;                     // shrink by 2, 4 or 8 while decoding, staying at least 120
    while (scale < 8 && w / (scale * 2) >= COVER) scale *= 2;
    jpegSize = max(1, w / scale);
    TJpgDec.setJpgScale(scale);
    TJpgDec.setSwapBytes(true);        // same byte order the Mac version sent
    TJpgDec.setCallback(coverBlock);
    haveCover = TJpgDec.drawJpg(0, 0, jpeg, n) == JDR_OK;
    note("music: cover " + String(n / 1024) + " KB (biggest free block after " +
         String(biggestFreeBlock() / 1024) + " KB), " + String(w) + "px" + (haveCover ? "" : " (couldn't decode)"));
  } else {
    haveCover = false;
  }
  free(jpeg);
  if (hadSprites) makeMusicSprites();
  coverId = id;
  drawCover();
}

// ---- Asking the server what's playing ----
void checkMusic() {
  String answer, plain;
  if (!serverText("GET", "/music", answer)) return;
  if (!unscramble(answer, plain)) { note("music: can't unscramble (check DESK_KEY)"); return; }
  String f[7];
  if (splitLines(plain, f, 7) < 7) return;

  if (f[0] != spotifyState) note("music: " + f[0]);
  // Where the bar is now, by the Wio's own count
  long guess = position;
  if (playing) guess += (millis() - positionTime) / 1000;
  bool sameSong = f[3] == title && f[2].toInt() == songLength;
  bool wasPlaying = playing;

  spotifyState = f[0];
  signInDays = f[6].toInt();
  songLength = f[2].toInt();
  playing = spotifyState == "playing";
  long reported = f[1].toInt();
  // Small differences are just timing: keep the bar smooth. Real jumps (seeking, new song) show.
  if (!(sameSong && playing && wasPlaying && abs(reported - guess) <= 2)) {
    position = reported;
    positionTime = millis();
  }
  String newCover = f[5];

  if (spotifyState == "playing" || spotifyState == "paused") {
    title = f[3];
    artist = f[4];
    status = "";
  } else if (spotifyState == "idle") {
    title = "Nothing playing";
    artist = "Play something in Spotify";
    status = "";
    newCover = "";
  } else if (spotifyState == "signin") {
    title = "Sign in to Spotify";
    artist = "Open the login link on the Mac";
    status = "";
    newCover = "";
  } else {
    status = "Spotify trouble, retrying";
  }

  if (newCover != coverId && (coversAllowed || newCover == "")) {
    if (newCover == "") {
      coverId = "";
      haveCover = false;
      drawCover();
    } else {
      downloadCover(newCover);
    }
  }
}

// Runs in every mode, so Music is up to date when you switch to it
void musicBackground(unsigned long now) {
  if (!wifiConnected) return;
  unsigned long every = musicShowing ? 3000 : 15000;
  if (!musicCheckNow && lastMusicCheck != 0 && now - lastMusicCheck < every) return;
  musicCheckNow = false;
  lastMusicCheck = now;
  checkMusic();
}

// ---------- The mode itself ----------
void musicEnter() {
  musicShowing = true;
  makeMusicSprites();
  drawCover();
}

void musicLeave() {
  musicShowing = false;
  musicInfo.deleteSprite();
  musicBottom.deleteSprite();
}

void musicUpdate(unsigned long now) {
  drawInfo(now);
  drawBottom(now);
}

void musicPress(Button b) {
  // Same buttons as the Mac version. There the helper turned "back" (left) into next track
  // and "skip" (right) into previous track, which is how Nora set it up. Keep that.
  const char *path = b == LEFT_BUTTON ? "/music/next" : b == RIGHT_BUTTON ? "/music/previous" : "/music/play";
  if (b == MIDDLE_BUTTON) {            // show the change straight away
    unsigned long now = millis();
    if (playing) position += (now - positionTime) / 1000;
    positionTime = now;
    playing = !playing;
  }
  String answer;
  if (serverText("POST", path, answer)) {
    answer.trim();
    if (answer != "ok") status = answer;
  }
  musicCheckNow = true;
}
