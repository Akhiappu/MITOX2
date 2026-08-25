#include "config.h"

// Max devices expected
String validDevices[MAX_DEVICES];
int deviceCount = 0;

const char  *Device_id,
            // *ssid     = "tracknab",                          // WiFi SSID
            // *password = "qatarnoppy";                        // WiFi Password
            // *ssid     = "Nishad",                          // WiFi SSID
            // *password = "21212121";
            *ssid     = "HUAWEI-B315-745B",                          // WiFi SSID
            *password = "622EG02LHLT";

char  device_id[12],
      default_SSID[10],                      // WiFi default SSID
      SSID[15],                              // Access point ssid to be received from WS
      PASS[20];                              // Access point pass created from SSID

String  ws_api,      // WebSocket API URL from JSON
        rest_api,    // Rest API URL from JSON
        ws_message,  // Incoming message from WS
        OTA_firmware,
        esp_now_data,
        list_api;

uint64_t  TIME_TO_SLEEP_TIMER,//2 * 60 * 60 * 1000000ULL;  // Standby time before shutdown after screen off in us
          OTA_REBOOT_TIMER  = 2 * 60 * 1000000ULL,// Delay for reboot after OTA update
          TRIP_END_TIMER,
          WAITING_TIMER;

uint32_t last_seq = 0;
uint8_t  lastTxMAC[6],
         esp_now_channel;

bool  ignitionDetected          = false, 
      incoming_message          = false,
      trip_end                  = false, 
      trip_start                = false, 
      OTA_enable                = false, 
      reboot                    = false, 
      breakdown                 = false,
      isOpenNetwork             = false,
      wifiConnected             = false,
      wsConnected               = false,
      reboot_timerrunning_flag  = false,
      esp_now_received          = false;

volatile bool otaInProgress = false; // global

esp_timer_handle_t sleep_timerHandle;   // sleep Timer handle
esp_timer_handle_t reboot_timerHandle;  // Reboot Timer handle

PowerState currentState = POWERDOWN;

//EEPROM storage
Preferences preferences;  // Preferences object for NVS


String mqtt_server;
uint16_t mqtt_port;

String mqtt_username;

bool mqtt_ssl;

uint16_t mqtt_keepalive;

bool configLoaded = false;

String host = "";
uint16_t port = 80;
String bin = "";