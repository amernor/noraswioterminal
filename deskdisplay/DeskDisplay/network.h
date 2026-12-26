// Wi-Fi: keeps the connection up. Its details are shown on the System page.
#pragma once
#include "rpcWiFi.h"
#include "secrets.h"
#include "common.h"

bool wifiConnected = false;
int wifiBars = 0;                      // signal strength 0-3, for the top bar
bool wifiChanged = true;               // tells the top bar to redraw
unsigned long wifiLastTry = 0;
unsigned long wifiLastCheck = 0;

void networkStart() {
  WiFi.mode(WIFI_STA);
  WiFi.disconnect();
  WiFi.begin(WIFI_NAME, WIFI_PASSWORD);
  wifiLastTry = millis();
}

int barsFor(int rssi) {
  if (rssi >= -60) return 3;
  if (rssi >= -70) return 2;
  return 1;
}

// Checks the connection every 2 seconds, and tries again every 15 seconds while it's down.
void networkCheck(unsigned long now) {
  if (now - wifiLastCheck < 2000) return;
  wifiLastCheck = now;
  bool up = WiFi.status() == WL_CONNECTED;
  int bars = up ? barsFor(WiFi.RSSI()) : 0;
  if (up != wifiConnected || bars != wifiBars) wifiChanged = true;
  if (up != wifiConnected) note(up ? "wifi: connected, IP " + WiFi.localIP().toString() : "wifi: lost");
  wifiConnected = up;
  wifiBars = bars;
  if (!up && now - wifiLastTry > 15000) {
    WiFi.begin(WIFI_NAME, WIFI_PASSWORD);
    wifiLastTry = now;
  }
}
