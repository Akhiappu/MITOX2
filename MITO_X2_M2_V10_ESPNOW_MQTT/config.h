#ifndef CONFIG_H
#define CONFIG_H

#include <Arduino.h>
#include <WiFi.h>
#include <Update.h>
#include <ArduinoOTA.h>     // For OTA, update, MD5, Arduino.h
#include <Preferences.h>
#include <esp_now.h>
#include "esp_wifi.h"

// extern bool do_OTA;//////////////////////////////////////////////////
#define firmware_version  "10"
#define device_type       "MITOX2"
#define STATUS_LED        13

#define uS_TO_S_FACTOR    1000000ULL /* Conversion factor for micro seconds to seconds */

// Max devices expected
#define MAX_DEVICES 20  
extern String validDevices[MAX_DEVICES];
extern int deviceCount;

extern const char *Device_id,
                  *ssid,                  // WiFi SSID
                  *password;              // WiFi Password

extern char device_id[12],
            default_SSID[10],             // WiFi default SSID
            SSID[15],                     // Access point ssid to be received from WS
            PASS[20];                     // Access point pass created from SSID

extern String ws_api,                     // WebSocket API URL from JSON
              rest_api,                   // Rest API URL from JSON
              ws_message,                 // Incoming message from WS
              OTA_firmware,
              esp_now_data,
              list_api;

extern uint64_t TIME_TO_SLEEP_TIMER,     // Standby time before shutdown after screen off in us
                OTA_REBOOT_TIMER,
                TRIP_END_TIMER,
                WAITING_TIMER;

extern uint32_t last_seq;
extern uint8_t lastTxMAC[6],
               esp_now_channel;

extern bool ignitionDetected, 
            incoming_message,
            trip_end, 
            trip_start, 
            OTA_enable, 
            reboot, 
            breakdown,
            isOpenNetwork,
            wifiConnected,
            wsConnected,
            reboot_timerrunning_flag,
            esp_now_received;

extern volatile bool otaInProgress; // global

extern esp_timer_handle_t sleep_timerHandle,  // sleep Timer handle
                          reboot_timerHandle; // Timer handle

// States
enum PowerState {
  POWERDOWN,
  RUNNING,
  WAITING,
  STANDBY_ON
};
extern PowerState currentState;

// EEPROM storage
extern Preferences preferences;  // Preferences object for NVS                


extern String mqtt_server;
extern uint16_t mqtt_port;

extern String mqtt_username;

extern bool mqtt_ssl;

extern uint16_t mqtt_keepalive;

extern bool configLoaded;

extern String host;
extern uint16_t port;
extern String bin;
#endif
