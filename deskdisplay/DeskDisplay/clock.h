// Clock mode: 12-hour time and the date, set from the internet (NTP) over Wi-Fi.
// Asks for the time once Wi-Fi is up, then again every 6 hours to stay exact.
#pragma once
#include "rpcWiFi.h"
#include <WiFiUdp.h>
#include "common.h"
#include "network.h"

// ---------- Things to play with ----------
const int  UTC_OFFSET = -5;            // hours from UTC in winter. New York: -5
const bool US_DAYLIGHT_SAVING = true;  // +1 hour from 2nd Sunday of March to 1st Sunday of November
const uint16_t CLOCK_COLOR = TEXT;
// -----------------------------------------

WiFiUDP ntp;
unsigned long syncedEpoch = 0;         // seconds since 1970 (UTC) at the moment below
unsigned long syncedAt = 0;            // millis() when we got it
bool timeKnown = false;
unsigned long lastAsk = 0;
bool waitingForAnswer = false;

bool clockShowing = false;
long shownMinute = -1;

// ---- Asking the internet for the time ----
void askForTime() {
  IPAddress server;
  if (!WiFi.hostByName("pool.ntp.org", server)) {
    note("clock: can't look up pool.ntp.org");
    return;
  }
  note("clock: asking " + server.toString() + " for the time");
  uint8_t packet[48] = { 0 };
  packet[0] = 0x1B;                    // "client asking for the time"
  ntp.begin(2390);
  ntp.beginPacket(server, 123);
  ntp.write(packet, 48);
  ntp.endPacket();
  waitingForAnswer = true;
}

void checkForAnswer() {
  if (ntp.parsePacket() < 48) return;
  uint8_t packet[48];
  ntp.read(packet, 48);
  unsigned long since1900 = (unsigned long)packet[40] << 24 | (unsigned long)packet[41] << 16 |
                            (unsigned long)packet[42] << 8 | packet[43];
  syncedEpoch = since1900 - 2208988800UL;  // 1900 to 1970
  syncedAt = millis();
  timeKnown = true;
  waitingForAnswer = false;
  ntp.stop();
  note("clock: got the time");
}

// Runs in every mode, like the Wi-Fi check
void clockBackground(unsigned long now) {
  if (!wifiConnected) return;
  unsigned long wait = timeKnown ? 6UL * 3600 * 1000 : 10000;  // retry fast until it works
  if (lastAsk == 0 || now - lastAsk > wait) {
    lastAsk = now;
    askForTime();
  }
  if (waitingForAnswer) checkForAnswer();
}

// ---- Calendar math ----
// Days since 1970-01-01 for a date (works for any year after 1970)
long daysFromDate(int y, int m, int d) {
  y -= m <= 2;
  long era = y / 400;
  long yoe = y - era * 400;
  long doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
  long doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
  return era * 146097 + doe - 719468;
}

void dateFromDays(long z, int &y, int &m, int &d) {
  z += 719468;
  long era = z / 146097;
  long doe = z - era * 146097;
  long yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
  long doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
  long mp = (5 * doy + 2) / 153;
  d = doy - (153 * mp + 2) / 5 + 1;
  m = mp < 10 ? mp + 3 : mp - 9;
  y = yoe + era * 400 + (m <= 2);
}

// The date of the nth Sunday of a month, as days since 1970
long nthSunday(int y, int m, int n) {
  long first = daysFromDate(y, m, 1);
  int weekday = (first + 4) % 7;                 // 0 = Sunday
  return first + (7 - weekday) % 7 + (n - 1) * 7;
}

// Local time right now, in seconds since 1970
long localNow() {
  long t = syncedEpoch + (millis() - syncedAt) / 1000 + UTC_OFFSET * 3600L;
  if (US_DAYLIGHT_SAVING) {
    int y, m, d;
    dateFromDays(t / 86400, y, m, d);
    long start = nthSunday(y, 3, 2) * 86400 + 2 * 3600;   // 2am
    long end = nthSunday(y, 11, 1) * 86400 + 1 * 3600;    // 2am summer time = 1am winter time
    if (t >= start && t < end) t += 3600;
  }
  return t;
}

// ---- Drawing ----
const char *DAYS[] = { "Sunday", "Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday" };
const char *MONTHS[] = { "January", "February", "March", "April", "May", "June", "July",
                         "August", "September", "October", "November", "December" };

void drawCentered(const String &text, int y, int font, uint16_t color) {
  tft.setTextColor(color, BACK);
  tft.drawString(text, 160 - tft.textWidth(text, font) / 2, y, font);
}

void drawClock() {
  clearScreen();
  if (!timeKnown) {
    drawCentered(wifiConnected ? "Setting the time..." : "Waiting for Wi-Fi...", 110, 4, DIM);
    return;
  }
  long t = localNow();
  long days = t / 86400;
  int secondsToday = t % 86400;
  int hour = secondsToday / 3600;
  int minute = (secondsToday / 60) % 60;

  int hour12 = hour % 12 == 0 ? 12 : hour % 12;
  String time = String(hour12) + ":" + (minute < 10 ? "0" : "") + String(minute);
  String ampm = hour < 12 ? "AM" : "PM";

  // Time in the big font with AM/PM beside it, centered together
  int timeWidth = tft.textWidth(time, 8);
  int ampmWidth = tft.textWidth(ampm, 4);
  int x = 160 - (timeWidth + 8 + ampmWidth) / 2;
  tft.setTextColor(CLOCK_COLOR, BACK);
  tft.drawString(time, x, 70, 8);
  tft.setTextColor(DIM, BACK);
  tft.drawString(ampm, x + timeWidth + 8, 70 + 75 - 28, 4);

  int y, m, d;
  dateFromDays(days, y, m, d);
  String date = String(DAYS[(days + 4) % 7]) + ", " + MONTHS[m - 1] + " " + String(d);
  drawCentered(date, 170, 4, DIM);
}

// ---------- The mode itself ----------
void clockEnter() {
  clockShowing = true;
  shownMinute = -2;                    // forces a redraw
}

void clockLeave() {
  clockShowing = false;
}

// Redraws only when the minute changes (or the time first arrives)
void clockUpdate(unsigned long now) {
  long minute = timeKnown ? localNow() / 60 : (wifiConnected ? -1 : -3);
  if (minute != shownMinute) {
    shownMinute = minute;
    drawClock();
  }
}

void clockPress(Button b) {}
