#include "Wifi_connect.h"
#include "config.h"


const unsigned long wifiAttemptInterval = 20 * 1000;                  // 20 seconds for WiFi attempt
unsigned long lastWiFiCheck = 0;


bool attemptWiFiConnection(bool isOpenNetwork) {
  WiFi.disconnect(true);
  WiFi.setHostname(device_id);
  WiFi.mode(WIFI_STA);

  if (isOpenNetwork) {
    Serial.print("Attempting to connect to open network: ");
    Serial.println(default_SSID);
    WiFi.begin(default_SSID);
    WiFi.setTxPower(WIFI_POWER_19_5dBm);
  } else {
    Serial.print("Attempting to connect to secured network: ");
    // Serial.println(ssid);
    // WiFi.begin(ssid, password);
    Serial.println(SSID);
    WiFi.begin(SSID, PASS);
    WiFi.setTxPower(WIFI_POWER_19_5dBm);
  }

  // // Periodically check WiFi state
  // if (millis() - lastWiFiCheck > 2000) { // every 2 sec
  //   lastWiFiCheck = millis();

  //   if (WiFi.status() == WL_CONNECTED) {
  //     Serial.println("Connected to WiFi!");
  //     Serial.printf("Signal Strength: %d dBm\n", WiFi.RSSI());
  //     return true;
  //   }
  // }

  unsigned long startTime = millis();
  while (millis() - startTime < wifiAttemptInterval) {
    if (WiFi.status() == WL_CONNECTED) {
      Serial.println("Connected to WiFi!");
      Serial.printf("Signal Strength: %d dBm\n", WiFi.RSSI());
      return true;
    }

    delay(500);
    Serial.print(".");
  }
  return false;
}

// bool attemptWiFiConnection(bool isOpenNetwork) {
//   if (WiFi.status() == WL_CONNECTED) {
//     return true; // already connected
//   }

//   // Every 2 sec just check status
//   if (millis() - lastWiFiCheck > 2000) {
//     lastWiFiCheck = millis();
//     if (WiFi.status() == WL_CONNECTED) {
//       Serial.println("Connected to WiFi!");
//       Serial.printf("Signal Strength: %d dBm\n", WiFi.RSSI());
//       Serial.print("IP: ");
//       Serial.println(WiFi.localIP());

//       int channel = WiFi.channel();
//       Serial.print("Wi-Fi Channel: ");
//       Serial.println(channel);
//       return true;
//     }
//   }

//   return false;
// }