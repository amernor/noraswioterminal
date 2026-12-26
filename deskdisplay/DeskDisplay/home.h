// Home: four tiles, Time / Music / Texts / Settings.
// Joystick up/down/left/right moves the outline; pressing the joystick opens that tile
// (DeskDisplay.ino does the opening). Middle button: play/pause music.
// Each tile only redraws when what it shows changes. Placeholder design: restyle freely.
#pragma once
#include "common.h"
#include "network.h"
#include "clock.h"
#include "music.h"
#include "texts.h"
#include "serverlink.h"

enum Tile { TIME_TILE, MUSIC_TILE, TEXTS_TILE, SETTINGS_TILE };
const char *TILE_LABELS[] = { "TIME", "MUSIC", "TEXTS", "SETTINGS" };

const int TILE_W = 160, TILE_H = 110, TILE_PAD = 3, TILE_ROUND = 8;
const int COVER_SMALL = 64;            // cover size on the Music tile

int selectedTile = TIME_TILE;
String tileShown[4];                   // what each tile last drew, to skip needless redraws
int progressShown = -1;
unsigned long homeChecked = 0;

int tileX(int t) { return (t % 2) * TILE_W; }
int tileY(int t) { return TOP + (t / 2) * TILE_H; }

// ---- What each tile shows, as a short string: if it changes, the tile redraws ----
String timeText(int &hour12, int &minute, bool &pm, String &date) {
  long t = localNow();
  int secondsToday = t % 86400;
  int hour = secondsToday / 3600;
  minute = (secondsToday / 60) % 60;
  hour12 = hour % 12 == 0 ? 12 : hour % 12;
  pm = hour >= 12;
  int y, m, d;
  long days = t / 86400;
  dateFromDays(days, y, m, d);
  date = String(DAYS[(days + 4) % 7]).substring(0, 3) + ", " + String(MONTHS[m - 1]).substring(0, 3) + " " + String(d);
  return String(hour12) + ":" + minute + pm + date;
}

String tileSignature(int t) {
  switch (t) {
    case TIME_TILE: {
      if (!timeKnown) return "unknown";
      int h, m; bool pm; String date;
      return timeText(h, m, pm, date);
    }
    case MUSIC_TILE:
      return spotifyState + title + artist + playing + coverId + haveCover;
    case TEXTS_TILE:
      return haveText ? textFrom + textUnread + (millis() - textReceivedAt) / 60000 : "none";
    default:
      return String(wifiBars) + wifiConnected + signInDays + spotifyState + serverProblem;
  }
}

// ---- Drawing ----
// Text that doesn't fit is cut short with "..."
String fitText(String text, int width, int font) {
  if (tft.textWidth(text, font) <= width) return text;
  while (text.length() > 0 && tft.textWidth(text + "...", font) > width) text.remove(text.length() - 1);
  return text + "...";
}

void drawTileFrame(int t) {
  int x = tileX(t), y = tileY(t);
  tft.fillRect(x, y, TILE_W, TILE_H, BACK);
  tft.fillRoundRect(x + TILE_PAD, y + TILE_PAD, TILE_W - 2 * TILE_PAD, TILE_H - 2 * TILE_PAD, TILE_ROUND, TILE);
  if (t == selectedTile) {
    tft.drawRoundRect(x + TILE_PAD, y + TILE_PAD, TILE_W - 2 * TILE_PAD, TILE_H - 2 * TILE_PAD, TILE_ROUND, SELECT);
    tft.drawRoundRect(x + TILE_PAD + 1, y + TILE_PAD + 1, TILE_W - 2 * TILE_PAD - 2, TILE_H - 2 * TILE_PAD - 2, TILE_ROUND - 1, SELECT);
  }
  tft.setTextColor(DIM, TILE);
  tft.drawString(TILE_LABELS[t], x + MARGIN, y + 10, 1);
}

void drawTimeTile() {
  int x = tileX(TIME_TILE) + MARGIN, y = tileY(TIME_TILE);
  if (!timeKnown) {
    tft.setTextColor(DIM, TILE);
    tft.drawString("Setting the time...", x, y + 50, FONT_SMALL);
    return;
  }
  int hour12, minute; bool pm; String date;
  timeText(hour12, minute, pm, date);
  String time = String(hour12) + ":" + (minute < 10 ? "0" : "") + String(minute);
  tft.setTextColor(TEXT, TILE);
  int w = tft.drawString(time, x, y + 26, 6);
  tft.setTextColor(DIM, TILE);
  tft.drawString(pm ? "PM" : "AM", x + w + 4, y + 52, FONT_SMALL);
  tft.drawString(date, x, y + 80, FONT_SMALL);
}

void drawSmallCover(int x, int y) {
  if (!haveCover) {
    tft.fillRoundRect(x, y, COVER_SMALL, COVER_SMALL, 4, FAINT);
    return;
  }
  static uint16_t row[COVER_SMALL];
  tft.setSwapBytes(true);              // same byte order as the big cover
  for (int r = 0; r < COVER_SMALL; r++) {
    int sy = r * COVER / COVER_SMALL;
    for (int c = 0; c < COVER_SMALL; c++) row[c] = cover[sy * COVER + c * COVER / COVER_SMALL];
    tft.pushImage(x, y + r, COVER_SMALL, 1, row);
  }
  tft.setSwapBytes(false);
}

void drawMusicTile() {
  int x = tileX(MUSIC_TILE) + MARGIN, y = tileY(MUSIC_TILE);
  int textX = x + COVER_SMALL + 8, textW = TILE_W - 2 * MARGIN - COVER_SMALL - 8;
  drawSmallCover(x, y + 22);
  if (spotifyState == "playing" || spotifyState == "paused") {
    tft.setTextColor(TEXT, TILE);
    tft.drawString(fitText(title, textW, FONT_SMALL), textX, y + 24, FONT_SMALL);
    tft.setTextColor(DIM, TILE);
    tft.drawString(fitText(artist, textW, FONT_SMALL), textX, y + 42, FONT_SMALL);
    if (playing) {                     // pause symbol while playing, like the Music screen
      tft.fillRect(textX, y + 66, 4, 12, TEXT);
      tft.fillRect(textX + 7, y + 66, 4, 12, TEXT);
    } else {
      tft.fillTriangle(textX, y + 65, textX, y + 79, textX + 11, y + 72, TEXT);
    }
  } else {
    tft.setTextColor(DIM, TILE);
    const char *line = spotifyState == "signin" ? "Sign in again" : spotifyState == "idle" ? "Nothing playing"
                     : spotifyState == "error" ? "Spotify trouble" : "Checking...";
    tft.drawString(fitText(line, textW, FONT_SMALL), textX, y + 44, FONT_SMALL);
  }
  progressShown = -1;                  // redraw the bar too
}

// The progress bar changes every few seconds, so it redraws on its own
void drawMusicProgress() {
  if (!(spotifyState == "playing" || spotifyState == "paused") || songLength <= 0) return;
  long at = position + (playing ? (millis() - positionTime) / 1000 : 0);
  if (at > songLength) at = songLength;
  int x = tileX(MUSIC_TILE) + MARGIN, y = tileY(MUSIC_TILE) + 94;
  int full = TILE_W - 2 * MARGIN;
  int filled = full * at / songLength;
  if (filled == progressShown) return;
  progressShown = filled;
  tft.fillRect(x, y, full, 4, FAINT);
  tft.fillRect(x, y, filled, 4, ACCENT);
}

void drawTextsTile() {
  int x = tileX(TEXTS_TILE) + MARGIN, y = tileY(TEXTS_TILE);
  if (!haveText) {
    tft.setTextColor(DIM, TILE);
    tft.drawString("No texts yet", x, y + 48, FONT_SMALL);
    return;
  }
  uint16_t color = colorFor(textFrom);
  int nameX = x;
  if (textUnread) {
    tft.fillCircle(x + 5, y + 46, 5, color);
    nameX += 16;
  }
  tft.setTextColor(color, TILE);
  tft.drawString(fitText(textFrom, TILE_W - MARGIN - (nameX - tileX(TEXTS_TILE)) - MARGIN, FONT_MEDIUM), nameX, y + 34, FONT_MEDIUM);
  unsigned long minutes = (millis() - textReceivedAt) / 60000;
  String ago = minutes == 0 ? "just now" : minutes < 60 ? String(minutes) + " min ago" : String(minutes / 60) + " hr ago";
  tft.setTextColor(DIM, TILE);
  tft.drawString(ago + (textUnread ? "" : "  (read)"), x, y + 70, FONT_SMALL);
}

void settingsRow(int y, const char *label, const String &value, uint16_t color) {
  int x = tileX(SETTINGS_TILE) + MARGIN;
  tft.setTextColor(DIM, TILE);
  tft.drawString(label, x, y, FONT_SMALL);
  tft.setTextColor(color, TILE);
  tft.drawString(value, x + 60, y, FONT_SMALL);
}

void drawSettingsTile() {
  int y = tileY(SETTINGS_TILE);
  settingsRow(y + 26, "Wi-Fi", wifiConnected ? String(wifiBars) + " of 3 bars" : "off", wifiConnected ? ACCENT : BAD);
  if (spotifyState == "signin") settingsRow(y + 48, "Spotify", "sign in", BAD);
  else if (signInDays < 0) settingsRow(y + 48, "Spotify", "...", DIM);
  else settingsRow(y + 48, "Spotify", String(signInDays) + " days", signInDays < 14 ? WARN : ACCENT);
  if (serverProblem == "") settingsRow(y + 70, "Server", "ok", ACCENT);
  else settingsRow(y + 70, "Server", fitText(serverProblem, 80, FONT_SMALL), BAD);
}

void drawTile(int t) {
  drawTileFrame(t);
  if (t == TIME_TILE) drawTimeTile();
  else if (t == MUSIC_TILE) drawMusicTile();
  else if (t == TEXTS_TILE) drawTextsTile();
  else drawSettingsTile();
  tileShown[t] = tileSignature(t);
}

// ---------- The mode itself ----------
void homeEnter() {
  for (int t = 0; t < 4; t++) drawTile(t);
  drawMusicProgress();
}

void homeLeave() {}

void homeUpdate(unsigned long now) {
  if (now - homeChecked < 250) return;
  homeChecked = now;
  for (int t = 0; t < 4; t++) {
    if (tileSignature(t) != tileShown[t]) drawTile(t);
  }
  drawMusicProgress();
}

void homePress(Button b) {
  if (b == MIDDLE_BUTTON) {
    musicPress(MIDDLE_BUTTON);
    tileShown[MUSIC_TILE] = "";        // show the new play/pause state now
  }
}

// dx/dy: -1, 0 or 1 from the joystick
void homeMove(int dx, int dy) {
  int col = selectedTile % 2, row = selectedTile / 2;
  col = constrain(col + dx, 0, 1);
  row = constrain(row + dy, 0, 1);
  int next = row * 2 + col;
  if (next == selectedTile) return;
  int old = selectedTile;
  selectedTile = next;
  drawTile(old);
  drawTile(next);
  drawMusicProgress();
}
