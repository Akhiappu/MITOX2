/*
  bypasses ignition detection check as the hardware directly powers from ignition than battery power (line 279)
  wifi disconnect erases previous config - wifconnect - line 9
  non blocking wifi connection - wificonnect
  esp-now added
  nfc reader active all the time
  OTA restart for other conditions
  v4.0
  removed the device id filter while receiving esp now message
  disabled calling list api in handlewifi function
  client.close() in checkPingTimeout & checkPongTimeout
  pingTimeout = 31 (awaitingPing removed from checkPingTimeout) & pongTimeout = 10
  restart if wsConnected is false in handleWebSocketConnection
  v4.1
  ota_enable for arduino ota update
  removed server ota update
  v10
  added mqtt
  changed config_file_check() to return bool from void
*/
#include <ArduinoJson.h>
#include <esp_task_wdt.h>
#include "config.h"
#include "device_id.h"
#include "OTA.h"
#include "Wifi_connect.h"
// #include "WS_connect.h"
#include "SSID_manager.h"
#include "S3.h"
#include "esp_now_rx_tx.h"
#include "mqtt.h"

#define RXD2 40
#define TXD2 39

// #define RXD2 9
// #define TXD2 8

// #define RXD2 6
// #define TXD2 5

#define NFC_POW           33
#define BUZZER            45
#define IGN_DET_PIN       16
#define CONFIGURE_BUTTON  0
#define RELAY_PIN         42
#define WDT_TIMEOUT       60  // seconds

#define NFC_BAUD          115200

#define MAX_BUF 32
uint8_t buf[MAX_BUF];
int bufIndex = 0;
unsigned long lastByteTime = 0;
// Broadcast MAC (FF:FF:FF:FF:FF:FF)
uint8_t broadcastAddress[] = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};
const unsigned long PACKET_TIMEOUT = 30; // ms gap = end of packet
static int seq_num = 1;
char message[200];
unsigned long lastWiFiAttempt = 10000;
// String uid = "";

// uint64_t  relay_timer = 3 * 60 * 1000000ULL;

bool  sleep_flag        = false,
      reboot_flag       = false,
      isWaitingForDelay = false,
      waiting_flag      = false,
      gotchannel        = false;

int   send_ign_notification = 0;

// Timers and constants
const unsigned long SCREEN_OFF_DELAY              = 10 * 1000,                  // Delay to screen off after ignition loss
                    POWERDOWN_STATE_TO_SLEEP      = 10 * 1000,                  // Wait period to direct shutdown in powerdown state
                    wsAttemptInterval             = 5 * 1000,                   // 5 seconds for WebSocket attempt
                    wifiRetryDelay                = 10 * 1000,
                    WIFI_TIMEOUT                  = 30 * 1000;                  // 
// const unsigned long timer = 2 * 60 * 1000;

// uint64_t trip_end_timer_interval  = (15 * 60 * 1000000ULL); // Waiting time if trip was not stopped

unsigned long stateStartTime = 0;
// unsigned long relay = 0;///////////////////////////////////////

esp_timer_handle_t waitingtime_timerHandle;

// Create an instance of the HardwareSerial class for Serial 2
HardwareSerial NFCSerial(1);

// Variables for data processing
bool capturing              = false;      // Flag to indicate capture status
String extractedHexData     = "";         // Buffer to store extracted hex data
String capturedString       = "";         // Captured string in original format
byte convertedByteData[100];              // Buffer to store converted byte data (adjust size as needed)
int byteIndex               = 0;          // Index for storing byte data

bool ignition_flag                = true;
const unsigned long debounceDelay = 50;   // Debounce delay in milliseconds

const int DATA_LENGTH       = 14,         // Length of the relevant data (04E6529A1E7A80)
          DATA_START_INDEX  = 22;         // bulk module

// esp_timer_handle_t test_timerHandle;////////////////////////////////////
// void IRAM_ATTR isr() {
//   interruptTriggered = true; 
// }

TaskHandle_t WiFiTaskHandle = NULL;


void sleepCallback(void* arg) {           // Callback function for sleep timer
  OTA_enable = true;                      // Time to sleep timer would enable OTA update checking
} 

void rebootCallback(void* arg) {          // Callback function for sleep timer
  reboot_flag = true;
}

void tripendwaitCallback(void* arg) {           // Callback function for sleep timer
  trip_end = true;
  Serial.println("trip end true");
}

void waitingtimeCallback(void* arg){//////////////////////////////////////////////
  waiting_flag = true;              // Waiting timer to end waiting state
}


void setup() {
  // Serial Monitor
  Serial.begin(115200);
  delay(2000);
  Serial.print("\nv");
  Serial.println(firmware_version);
  
  pinMode(NFC_POW, OUTPUT);
  pinMode(BUZZER, OUTPUT);
  pinMode(STATUS_LED, OUTPUT);  //Active low
  pinMode(IGN_DET_PIN, INPUT);
  pinMode(RELAY_PIN, OUTPUT);

  // digitalWrite(NFC_POW, HIGH);
  digitalWrite(BUZZER, LOW);
  // digitalWrite(STATUS_LED, LOW);
  digitalWrite(STATUS_LED, HIGH);
  digitalWrite(RELAY_PIN, HIGH);
  // delay(1000);

  // attachInterrupt(IGN_DET, isr, RISING); //ignition detect interrupt 

  ////********** WRITE ONLY FIRST TIME **********///
  // Device_id = "X20A3QA";
  // write_dev_id();
  ////********** WRITE ONLY FIRST TIME **********///

  load_dev_id();

  /* Create default ssid and pass with device id */
  strcpy(default_SSID, "XD000QA");

  Serial.print("Default SSID: ");
  Serial.println(default_SSID);
  /***********************************************/

  // setupWebSocket();
  // setup_esp_now();
  digitalWrite(NFC_POW, HIGH);    // Turn on NFC reader
  // Start Serial 2 with the defined RX and TX pins and a baud rate of 9600
  NFCSerial.begin(NFC_BAUD, SERIAL_8N1, RXD2, TXD2);
  Serial.println("Serial 2 started...");

  // write_SSID(); ///////////////////////////////////////////////////////////////////
  // Load SSID from flash and generate pass
  load_SSID();

  /* If loaded SSID is empty use default creds else use acquired cred */
  if (SSID[0] == '\0') {
    isOpenNetwork = true;
  } else {
    isOpenNetwork = false;
    generatePassword(SSID, PASS);           /////////////////////// Create password with SSID
    Serial.print("Password: ");
    Serial.println(PASS);
  }
  
  // check_ignition();
}

void loop()
{
    if (otaInProgress)
    {
        ArduinoOTA.handle();
        return;
    }

    handleWiFiConnection();

    if (wifiConnected)
    {
        if (!configLoaded)
        {
            Serial.println("Fetching configuration...");

            if (config_file_check(false))
            {
                Serial.println("Configuration loaded");

                setupMQTT();

                arduino_ota();

                configLoaded = true;
            }
        }

        handleMQTTConnection();
        ArduinoOTA.handle();
    }        

    // switch(currentState)
    // {
    //     case POWERDOWN:
    //         handle_POWERDOWN();
    //         break;

    //     case RUNNING:
    //         handle_RUNNING();
    //         break;

    //     case WAITING:
    //         handle_WAITING();
    //         break;

    //     case STANDBY_ON:
    //         handle_STANDBY_ON();
    //         break;
    // }

    handle_esp_now();

    read_NFC();

    // timeout-based flush for Reader 2
    if (bufIndex > 0 && (millis() - lastByteTime > PACKET_TIMEOUT))
    {
        printBuffer(buf, bufIndex);
        parsePacket(buf, bufIndex);
        bufIndex = 0;
    }
}

// void loop() {
//   if (wifiConnected){
//     ArduinoOTA.handle();
//   }
  
//   // if (!isWaitingForDelay)         // Restrict wifi checking if ignition is off until trip is completed and/or screen is off
//   handleWiFiConnection();       // Handle WiFi connections non-blockingly

//   if (!OTA_enable) {
//     handleMQTTConnection();
//   }

//   // check_ignition();///////////////////////////////////////////////////////////

//   // send_ignition_notification();

//   switch (currentState) {
//     case POWERDOWN:
//       handle_POWERDOWN();
//       break;

//     case RUNNING:
//       handle_RUNNING();
//       break;
    
//     case WAITING:
//       handle_WAITING();
//       break;

//     case STANDBY_ON:
//       handle_STANDBY_ON();
//       break;
//   }

//   /* Forced OTA update */
//   if (OTA_enable){
//     // digitalWrite(NFC_POW, LOW);
//     if (esp_timer_is_active(waitingtime_timerHandle)) {     
//       esp_timer_stop(waitingtime_timerHandle);                // Stop timer if already running
//     }
//     if (esp_timer_is_active(sleep_timerHandle)) {
//       esp_timer_stop(sleep_timerHandle);                      // Stop timer if already running
//     }

//     ArduinoOTA.handle();      
//   }

//   /* Forced Reboot */
//   if (reboot){
//     reboot = false;
//     while(1){
//       ESP.restart();
//       delay(100);
//     }
//   }

//   check_incoming_ws();

//   handle_esp_now();
// }


// void check_ignition(){
//   ignitionDetected = true;                                        // Force ignition ON during boot for devices with no ignition input
//   Serial.println("Ignition ON detected");
//   send_ign_notification = true;  
// }

// void send_ignition_notification(){
//   if (mqttConnected && send_ign_notification) {
//     StaticJsonDocument<200> doc;

//     doc["device_id"] = device_id;
//     doc["firmware_ver"] = firmware_version;
//     doc["type"] = device_type;
//     doc["ignition"] = ignitionDetected;

//     String payload;
//     serializeJson(doc, payload);

//     Serial.println("payload: " + payload);
  
//     // client.send(payload);
//     mqttPublish(EVENT, payload);

//     send_ign_notification = false;
//   }
// }

// void handle_POWERDOWN(){
//   static bool ignition = false;
//   if (ignitionDetected) {
//     if (!ignition){
//       currentState = RUNNING;               // Transition state after press completion
//       Serial.println("Switching to RUNNING state");
//       ignition = true;
//     }
//   }
//   else if (millis() - stateStartTime >= POWERDOWN_STATE_TO_SLEEP) {   // Ignition loss in powerdown state, goes to sleep
//     Serial.println("Going to sleep from powerdown state");
//     go_to_sleep(false);
//   }
// } 

// void handle_RUNNING(){
//   static unsigned long ignitionLowStartTime = 0;  // Tracks when ignitionDetected turned LOW
//   // ignition = false;
//   // static bool isWaitingForDelay = false;          // Indicates if the 10-second delay is active
//   // static int count = 1;

//   if (!ignitionDetected) {
//     Serial.println("Ignition lost. Moving to WAITING state...");
//     if (esp_timer_is_active(waitingtime_timerHandle)) {     
//       esp_timer_stop(waitingtime_timerHandle);                // Stop timer if already running
//     }
//     esp_timer_start_once(waitingtime_timerHandle, WAITING_TIMER);
//     currentState = WAITING; // Transition state after press completion
//     // digitalWrite(NFC_POW, LOW);
//     stateStartTime = millis();

//     if (wsConnected)
//       wsConnected = attemptWebSocketConnection(ws_api);      // re-connects to get the parameters
//   }
//   else {
//     read_NFC();
//     // timeout-based flush for Reader 2
//     if (bufIndex > 0 && (millis() - lastByteTime > PACKET_TIMEOUT)) {
//       printBuffer(buf, bufIndex);
//       parsePacket(buf, bufIndex);
//       bufIndex = 0;
//     }

//     // if (wsConnected) 
//     //   digitalWrite(NFC_POW, HIGH);
//     // else
//     //   digitalWrite(NFC_POW, LOW);
//     // If ignitionDetected becomes HIGH during the waiting period, reset the flag
//     // isWaitingForDelay = false;
//     // ignition = false;
//     // if (esp_timer_is_active(waitingtime_timerHandle)) {     
//     //   esp_timer_stop(waitingtime_timerHandle);                // Stop timer if already running
//     // }
//   }
// }

// void handle_WAITING(){
//   if (waiting_flag) {
//     waiting_flag = false;
//     Serial.println("Starting STANDBY state...");
//     currentState = STANDBY_ON;
//     if (esp_timer_is_active(sleep_timerHandle)) {     
//       esp_timer_stop(sleep_timerHandle);                // Stop timer if already running
//     }
//     esp_timer_start_once(sleep_timerHandle, TIME_TO_SLEEP_TIMER);    // Start sleep timer to shutdown and sleep
//     stateStartTime = millis();
//   }
//   else if (ignitionDetected) {                              // Ignition turns on while in waiting state
//     /* Ignition turns on when screen is off */
//     if (esp_timer_is_active(waitingtime_timerHandle)) {     
//       esp_timer_stop(waitingtime_timerHandle);                // Stop timer if already running
//     }
//     // if (esp_timer_is_active(reboot_timerHandle)) {     
//     //   esp_timer_stop(reboot_timerHandle);                // Stop timer if already running
//     // }
//     // reboot_timerrunning_flag = false;
//     stateStartTime = millis();
//     currentState = RUNNING; // Transition state after press completion
//     Serial.println("Switching to RUNNING state");
//   }

//   // /** Direct shutdown if there is no trip **/
//   // if (!trip_start && !trip_end && !reboot_timerrunning_flag){
//   //   Serial.println("No trip detected");
//   //   go_to_sleep(true);
//   // }
// }

// void handle_STANDBY_ON(){
//   /** Direct shutdown if breakdown **/
//   // if (breakdown) {
//   //   Serial.println("Bus breakdown");
//   //   go_to_sleep(true);
//   // }

//   if (sleep_flag){
//     sleep_flag = false;
//     go_to_sleep(true);
//   }

//   /* Ignition turns on when screen is off */
//   if (ignitionDetected) {    
//     if (esp_timer_is_active(sleep_timerHandle)) {
//       esp_timer_stop(sleep_timerHandle);                // Stop timer if already running
//     }
//     // if (esp_timer_is_active(reboot_timerHandle)) {     
//     //   esp_timer_stop(reboot_timerHandle);                // Stop timer if already running
//     // }
//     // reboot_timerrunning_flag = false;
//     // digitalWrite(STATUS_LED, LOW);

//     currentState = RUNNING; // Transition state after press completion
//     Serial.println("Switching to RUNNING state");
//   }
// }


void read_NFC() {
  while (NFCSerial.available()) {
    uint8_t b = NFCSerial.read();
    lastByteTime = millis();

    // collect into buffer
    if (bufIndex < MAX_BUF) {
      buf[bufIndex++] = b;
    }
  }
}

void parsePacket(uint8_t *data, int len) {
  String uid = "";
  if (len > 5 && data[0] == 0x43 && data[1] == 0x4D) {
    // M2 format
    uint8_t uidLen = data[9];   // UID length
    int uidStart = 11;           // UID starts at index 12
    for (int i = 0; i < uidLen; i++) {
      char hexByte[3];
      sprintf(hexByte, "%02X", data[uidStart + i]);
      uid += hexByte;
    }
  } else {
    // M1 format (raw UID)
    if (len == 4) {
      // Reverse order if 4 bytes
      for (int i = len - 1; i >= 0; i--) {
        char hexByte[3];
        sprintf(hexByte, "%02X", data[i]);
        uid += hexByte;
      }
    } else {
      // M1 format (raw UID)
      for (int i = 0; i < len; i++) {
        char hexByte[3];
        sprintf(hexByte, "%02X", data[i]);
        uid += hexByte;
      }
    }
  }

  if (uid.length() > 0) {
    Serial.print("Card UID: ");
    Serial.println(uid);
    send(uid);  // your ESP-NOW send function
  }
}

void printBuffer(uint8_t *data, int len) {
  Serial.print("Buffer (len=");
  Serial.print(len);
  Serial.print("): ");
  for (int i = 0; i < len; i++) {
    if (data[i] < 0x10) Serial.print("0"); // leading zero
    Serial.print(data[i], HEX);
    Serial.print(" ");
  }
  Serial.println();
}


void send(String &uid){
  if (!mqttConnected)
    {
        Serial.println("MQTT not connected");
        return;
    }

  // Create JSON payload
  StaticJsonDocument<256> doc;

  doc["device_id"] = device_id;
  doc["firmware_ver"] = firmware_version;
  doc["type"] = device_type;
  doc["string"] = uid;
  doc["seq"] = seq_num++;

  String payload;
  serializeJson(doc, payload);

  Serial.println(payload);

  if (mqttPublish(EVENT, payload))
  {
      Serial.println("Data sent successfully!");

      digitalWrite(STATUS_LED, HIGH);
      delay(250);
      digitalWrite(STATUS_LED, LOW);
  }
  else
  {
      Serial.println("MQTT Publish Failed");
  }

  esp_now_received = false;
}

// Send the same message on all Wi-Fi channels
void sendBroadcast() {
  // if (!gotchannel){
  for (int ch = 1; ch <= 13; ch++) {
    // WiFi.disconnect(true);          // reset Wi-Fi before changing channel
    // WiFi.mode(WIFI_STA);
    esp_wifi_set_channel(ch, WIFI_SECOND_CHAN_NONE);
    esp_now_send(broadcastAddress, (uint8_t *)message, strlen(message));
    Serial.printf("Sent on channel %d\n", ch);

    // esp_now_deinit(); // cleanup before switching channel
    delay(10);        // small delay between channels
  }
}


// void check_incoming_ws(){
//   /* Incoming websocket message while running */
//   if (incoming_message){
//     StaticJsonDocument<200> doc;
    
//     // Parse the JSON payload
//     DeserializationError error = deserializeJson(doc, ws_message);
//     if (error) {
//       Serial.print("Failed to parse JSON: ");
//       Serial.println(error.f_str());
//       return;
//     }
//     else if (doc.containsKey("status")) {
//       bool status = doc["status"];
//       Serial.print("Status: ");
//       Serial.println(status ? "true" : "false");

//       if (status) {
//         // Trigger buzzer and LED
//         // digitalWrite(BUZZER, HIGH);
//         // digitalWrite(STATUS_LED, LOW);
//         digitalWrite(STATUS_LED, HIGH);
//         delay(250);
//         // digitalWrite(BUZZER, LOW);
//         // digitalWrite(STATUS_LED, HIGH);
//         digitalWrite(STATUS_LED, LOW);
//         // Serial.println("Beep and blink completed.");
//       } else {
//         Serial.println("Status is false. No action taken.");
//       }
//     }

//     // Access and print the values
//     if (!doc["SSID"] || doc["SSID"].as<const char*>()[0] == '\0') { // Copies only if data is present
//       Serial.println("SSID is missing or empty in JSON");
//     }else if (strcmp(SSID, doc["SSID"]) == 0){                     // Received SSID is same as saved SSID
//       Serial.println("No update to SSID");
//     }else {
//       strncpy(SSID, doc["SSID"], sizeof(SSID) - 1);
//       SSID[sizeof(SSID) - 1] = '\0'; // Ensure null termination
//       /* if SSID is not empty, save it in flash */
//       write_SSID();
//     }
//     // if (doc.containsKey("trip_start")) {
//     //   trip_start = doc["trip_start"].as<bool>();
//     // }
//     // if (doc.containsKey("trip_end")) {
//     //   trip_end = doc["trip_end"].as<bool>();
//     // }
//     if (doc.containsKey("OTA_enable")) {
//       OTA_enable = doc["OTA_enable"].as<bool>();
//     }
//     if (doc.containsKey("reboot")) {
//       reboot = doc["reboot"].as<bool>();
//     }
//     // if (doc.containsKey("breakdown")) {
//     //   breakdown = doc["breakdown"].as<bool>();
//     // }

//     doc.clear();

//     Serial.print("SSID: ");        ////////////////////////////////////////////////
//     Serial.println(SSID);
//     // Serial.print("trip_start: ");
//     // Serial.println(trip_start);
//     // Serial.print("trip_end: ");
//     // Serial.println(trip_end);

//     ws_message = "";
//     incoming_message = false;
//   }
// }


void check_fw_update(){
  if (wifiConnected && wsConnected){                             // If wifi and ws is connected, only then perform the fw update
    Serial.print("Wifi: ");
    Serial.println(wifiConnected);
    Serial.print("WS: ");
    Serial.println(wsConnected);
    if (wifiConnected && wsConnected){
      Serial.println("Checking firmware update before sleep");
      config_file_check(true);                // Sends true to enable checking of the firmware update
      
      if (reboot_timerrunning_flag){
        Serial.println("Reboot timer is active");
        return;
      }
    }
  }
}


void handleWiFiConnection()
{
    if (!wifiConnected)
    {
        if (attemptWiFiConnection(isOpenNetwork))
        {
            wifiConnected = true;
            configLoaded = false;
            // arduino_ota();
            // setup_esp_now();/////////////////////////////////////////////
            return;
        }

        isOpenNetwork = !isOpenNetwork;
        return;
    }

    if (WiFi.status() != WL_CONNECTED)
    {
        wifiConnected = false;
        mqttConnected = false;
        configLoaded = false;
        disconnectMQTT();
        digitalWrite(STATUS_LED,HIGH);
    }
}


// // WiFi connection status callback
// void handleWiFiConnection() {
//   if ((currentState == RUNNING || currentState == WAITING || currentState == STANDBY_ON) && !wifiConnected) {
//     if (attemptWiFiConnection(isOpenNetwork)) {
//       wifiConnected = true;
//       arduino_ota();              // Wireless LAN OTA update
//       config_file_check(false);   // AWS data fetching
//       setup_esp_now();
//       // list_api_get();   // device list api
//     }
//     else {
//       // If connection fails, switch mode and try again
//       Serial.println("\nConnection failed. Switching mode...");
//       isOpenNetwork = !isOpenNetwork;   // Alternate between open and password mode
//     }
//   }
//   else if (WiFi.status() != WL_CONNECTED) {
//     // digitalWrite(STATUS_LED, LOW);                           // Status led turned on when WS disconnected
//     digitalWrite(STATUS_LED, HIGH);                           // Status led turned off when WS disconnected
//     wifiConnected = false;
//     wsConnected = false;
//     client.close();
//   }
//   else if (wifiConnected && (deviceCount == 0)){
//     static unsigned long lastConnectionAttempt = 0;
//     const unsigned long AttemptInterval = 5000;
//     unsigned long currentMillis = millis();

//     if (currentMillis - lastConnectionAttempt >= AttemptInterval) {
//       lastConnectionAttempt = currentMillis;
//       // list_api_get();   // device list api
//     }
//   }
// }


// // WebSocket connection handling
// void handleWebSocketConnection() {
//   static unsigned long lastWSConnectionAttempt = 0;

//   if (wifiConnected && !wsConnected) {
//     unsigned long currentMillis = millis();

//     // Attempt every 5 seconds to connect to WebSocket if not connected
//     if (currentMillis - lastWSConnectionAttempt >= wsAttemptInterval) {
//       lastWSConnectionAttempt = currentMillis;
//       if (ws_api.isEmpty()) {  // Or use ws_api.length() == 0
//         config_file_check(false);
//       }
//       Serial.println("Connecting to websocket");
//       wsConnected = attemptWebSocketConnection(ws_api);
//       if (wsConnected){
//         digitalWrite(STATUS_LED, LOW);                            // Status led turned on when WS connected
//       } else {
//         digitalWrite(STATUS_LED, HIGH);                          // Status led turned off when WS disconnected
//         Serial.println("WS not connected. Restarting...");
//         reboot = true;
//       }
//     }

//     // if (WiFi.status() != WL_CONNECTED){
//     //   wifiConnected = false;
//     //   wsConnected = false;
//     //   client.close();
//     // }
//   }
  
//   else if (WiFi.status() != WL_CONNECTED){
//     // digitalWrite(NFC_POW, LOW);
//     wifiConnected = false;
//     wsConnected = false;
//     client.close();
//   }
// }


void handle_esp_now() {
  //Handle esp-now message
  if (esp_now_received){
    Serial.println(esp_now_data);
    if (esp_now_data.length() == 0){
      esp_now_received = false;
      return;
    }

    StaticJsonDocument<256> doc;
    // Parse the JSON payload
    DeserializationError error = deserializeJson(doc, esp_now_data);
    if (error) {
      Serial.print("Failed to parse JSON: ");
      Serial.println(error.f_str());
      return;
    }

    // uint32_t seq = 0;
    String seqStr = doc["seq"].as<String>();
    // Serial.println("INC seqstr: " + seqStr);
    uint32_t seq = (uint32_t)seqStr.toInt();
    Serial.print("INC seq: ");
    Serial.println(seq);
    Serial.print("last seq: ");
    Serial.println(last_seq);
    if(seq <= last_seq) {
        esp_now_received = false;
        Serial.println("DUPLICATE FOUND");
        last_seq = seq;
        // Duplicate or old message — ignore
        return;
    }
    last_seq = seq;

    String devId = "";
    if (doc.containsKey("device_id")) {
      devId = doc["device_id"].as<String>();
    }
    Serial.println("Device ID: " + devId);

    doc.clear();

    // if (isDeviceValid(devId)) {
    //   Serial.println("✅ Device is valid. Sending message...");

      // Send ACK
      if (!esp_now_is_peer_exist(lastTxMAC)) {
        esp_now_peer_info_t peerInfo = {};
        memcpy(peerInfo.peer_addr, lastTxMAC, 6);
        peerInfo.channel = 0;   // use same WiFi channel
        peerInfo.encrypt = false;
        esp_now_add_peer(&peerInfo);
        Serial.println("TX peer added for ACK");
      }

      const char *ack = "{\"ack\":\"OK\"}";
      esp_now_send(lastTxMAC, (uint8_t*)ack, strlen(ack));

      if (mqttPublish(EVENT, esp_now_data)) {
        Serial.println("Data sent successfully!");
      } else {
        Serial.println("Failed to send data!");
      }
    // } else {
    //   Serial.println("❌ Device not in list, ignoring.");
    // }
    esp_now_data = "";

    esp_now_received = false;
  }
}