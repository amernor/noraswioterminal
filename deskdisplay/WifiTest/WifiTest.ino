// WifiTest: proves the Wio's Wi-Fi works.
// Shows the wireless chip's firmware version, connects, and shows the IP address.
// If it can't connect, it lists the networks it can see (2.4 or 5 GHz).
// Press the top-left button to try again.

#include "TFT_eSPI.h"
#include "rpcWiFi.h"
#include <erpc/erpc_port.h>
#include "secrets.h"

TFT_eSPI tft;

void say(const String &text, uint16_t color = TFT_WHITE) {
  tft.setTextColor(color, TFT_BLACK);
  tft.println(text);
  Serial.println(text);
}

void listNetworks() {
  say("Networks I can see:", TFT_YELLOW);
  int n = WiFi.scanNetworks();
  if (n <= 0) say("  none");
  for (int i = 0; i < n && i < 10; i++) {
    String band = WiFi.channel(i) > 14 ? "5GHz" : "2.4GHz";
    say("  " + WiFi.SSID(i) + "  " + band + "  " + String(WiFi.RSSI(i)) + "dB");
  }
}

void tryWifi() {
  tft.fillScreen(TFT_BLACK);
  tft.setCursor(0, 0);
  tft.setTextFont(2);

  char *version = rpc_system_version();
  say("Wi-Fi chip firmware: " + String(version));
  erpc_free(version);

  say("Connecting to " + String(WIFI_NAME) + " ...");
  WiFi.mode(WIFI_STA);
  WiFi.disconnect();
  delay(500);
  WiFi.begin(WIFI_NAME, WIFI_PASSWORD);

  unsigned long start = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - start < 20000) {
    delay(500);
  }

  if (WiFi.status() == WL_CONNECTED) {
    say("Connected!", TFT_GREEN);
    say("IP address: " + WiFi.localIP().toString(), TFT_GREEN);
    say("Signal: " + String(WiFi.RSSI()) + "dB");
  } else {
    say("Could not connect.", TFT_RED);
    listNetworks();
  }
  say("");
  say("Top-left button: try again", TFT_DARKGREY);
}

void setup() {
  Serial.begin(115200);
  pinMode(WIO_KEY_A, INPUT_PULLUP);
  tft.begin();
  tft.setRotation(3);
  tryWifi();
}

void loop() {
  if (digitalRead(WIO_KEY_A) == LOW) tryWifi();
  delay(50);
}
