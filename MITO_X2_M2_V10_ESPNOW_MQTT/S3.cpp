#include "S3.h"
#include "config.h"
#include "OTA.h"
// #include "WS_connect.h"

#include <ArduinoJson.h>
#include <HTTPClient.h>
// #include <ArduinoWebsockets.h>


// S3 URL where the config file is stored 
const char* config_file = "https://mitox.s3.us-east-1.amazonaws.com/mqtt/config_file_mitoX_mqtt.txt";
 

bool config_file_check(bool checkFirmware)
{
    if (WiFi.status() != WL_CONNECTED) {
      Serial.println("Cannot fetch config: WiFi is not connected");
      return false;
    }

    HTTPClient http;
    http.setReuse(false);
    http.setTimeout(10000);

    Serial.print("URL: ");
    Serial.println(config_file);

    if (!http.begin(config_file)) {
      Serial.println("Failed to initialize HTTP client");
      return false;
    }

    int httpCode = http.GET();

    if (httpCode == HTTP_CODE_OK)
    {
        String payload = http.getString();

        StaticJsonDocument<300> doc;

        DeserializationError error = deserializeJson(doc, payload);

        if (error)
        {
            Serial.print("Failed to parse JSON: ");
            Serial.println(error.f_str());

            http.end();
            return false;
        }

        // Serial.println(payload);

        JsonObject mqtt = doc["mqtt"];

        mqtt_server    = mqtt["host"].as<String>();
        mqtt_port      = mqtt["port"];
        mqtt_ssl       = mqtt["ssl"];
        mqtt_keepalive = mqtt["keepalive"];

        JsonObject device = doc["devices"]["mitox2"];

        mqtt_username = device["username"].as<String>();

        JsonObject ota = device["ota"];

        OTA_firmware = ota["firmware"].as<String>();
        host     = ota["host"].as<String>();
        port     = ota["port"];
        bin     = ota["path"].as<String>();

        Serial.print("mqtt_server: ");
        Serial.println(mqtt_server);

        Serial.print("mqtt_port: ");
        Serial.println(mqtt_port);

        Serial.print("mqtt_username: ");
        Serial.println(mqtt_username);

        Serial.print("OTA firmware ver: ");
        Serial.println(OTA_firmware);

        Serial.print("Current firmware ver: ");
        Serial.println(firmware_version);

        Serial.print("ota_host: ");
        Serial.println(host);

        Serial.print("ota_port: ");
        Serial.println(port);

        Serial.print("ota_path: ");
        Serial.println(bin);

        doc.clear();

        http.end();

        /*
         * Firmware check happens only after the configuration
         * has been successfully downloaded and parsed.
         */
        if (checkFirmware && OTA_firmware.length() > 0)
        {
            if (compareFirmwareVersions(OTA_firmware, firmware_version) > 0)
            {
                Serial.println("Firmware upgrade required");
                execOTA();
            }
            else
            {
                Serial.println("Firmware is up to date");
            }
        }

        return true;
    }

    Serial.print("Error fetching the JSON file: ");
    Serial.println(httpCode);

    Serial.print("HTTP error: ");
    Serial.println(http.errorToString(httpCode));

    http.end();

    return false;
}


// Function to compare firmware versions
int compareFirmwareVersions(String newVersion, const char* currentVersion) {
  int newParts[3] = {0}, currentParts[3] = {0};
  sscanf(newVersion.c_str(), "%d.%d.%d", &newParts[0], &newParts[1], &newParts[2]);
  sscanf(currentVersion, "%d.%d.%d", &currentParts[0], &currentParts[1], &currentParts[2]);

  for (int i = 0; i < 3; i++) {
    if (newParts[i] != currentParts[i]) {
      return newParts[i] - currentParts[i];
    }
  }
  return 0;
}
