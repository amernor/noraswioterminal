// SecureTest: can the Wio load an https page from Cloudflare, and what does it cost?
// Shows free memory before and after, how long it took, and the first lines of the page.
// Press the top-left button to try again.

#include "TFT_eSPI.h"
#include "rpcWiFi.h"
#include <rpcWiFiClientSecure.h>
#include <malloc.h>
#include "secrets.h"

const char *HOST = "www.cloudflare.com";
const char *PATH = "/cdn-cgi/trace";   // a tiny text page Cloudflare serves

TFT_eSPI tft;

// Main memory pool: the gap above the heap, plus freed space inside it.
// (Measuring from this program's stack gave negative numbers: the Wi-Fi library
// runs it as a task whose stack sits inside the heap.)
extern char __StackLimit;
long freeMemory() {
  return ((char *)&__StackLimit - (char *)sbrk(0)) + mallinfo().fordblks;
}

void say(const String &text, uint16_t color = TFT_WHITE) {
  tft.setTextColor(color, TFT_BLACK);
  tft.println(text);
  Serial.println(text);
}

void test() {
  tft.fillScreen(TFT_BLACK);
  tft.setCursor(0, 0);
  tft.setTextFont(2);

  if (WiFi.status() != WL_CONNECTED) {
    say("Connecting to Wi-Fi...");
    WiFi.mode(WIFI_STA);
    WiFi.begin(WIFI_NAME, WIFI_PASSWORD);
    unsigned long start = millis();
    while (WiFi.status() != WL_CONNECTED && millis() - start < 20000) delay(500);
    if (WiFi.status() != WL_CONNECTED) {
      say("No Wi-Fi. Run WifiTest first.", TFT_RED);
      return;
    }
  }

  long before = freeMemory();
  long lowest = before;
  say("Free memory before: " + String(before / 1024) + " KB");

  WiFiClientSecure client;
  unsigned long start = millis();
  say("Opening https://" + String(HOST) + " ...");
  if (!client.connect(HOST, 443)) {
    say("Secure connection FAILED", TFT_RED);
    return;
  }
  lowest = min(lowest, freeMemory());
  say("Connected in " + String(millis() - start) + " ms", TFT_GREEN);

  client.print(String("GET ") + PATH + " HTTP/1.1\r\nHost: " + HOST + "\r\nConnection: close\r\n\r\n");

  String status = "";
  int shown = 0;
  bool body = false;
  unsigned long waitStart = millis();
  while ((client.connected() || client.available()) && millis() - waitStart < 10000) {
    if (!client.available()) { delay(10); continue; }
    String line = client.readStringUntil('\n');
    line.trim();
    lowest = min(lowest, freeMemory());
    if (status == "") status = line;
    if (body && shown < 6 && (line.startsWith("ip=") == false)) {   // keep your IP off the screen
      say("  " + line, TFT_DARKGREY);
      shown++;
    }
    if (line == "") body = true;
  }
  client.stop();

  say("Answer: " + status, status.indexOf("200") > 0 ? TFT_GREEN : TFT_RED);
  say("Total time: " + String(millis() - start) + " ms");
  say("Lowest free memory: " + String(lowest / 1024) + " KB (used " +
      String((before - lowest) / 1024) + " KB)");
  say("Free memory after: " + String(freeMemory() / 1024) + " KB");
  say("");
  say("Top-left button: try again", TFT_DARKGREY);
}

void setup() {
  Serial.begin(115200);
  pinMode(WIO_KEY_A, INPUT_PULLUP);
  tft.begin();
  tft.setRotation(3);
  test();
}

void loop() {
  if (digitalRead(WIO_KEY_A) == LOW) test();
  delay(50);
}
