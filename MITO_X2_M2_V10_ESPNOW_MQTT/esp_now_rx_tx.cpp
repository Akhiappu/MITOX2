#include "esp_now_rx_tx.h"
#include "config.h"


// Callback when data is received
void OnDataRecv(const esp_now_recv_info_t *info, const uint8_t *incomingData, int len) {
  Serial.println("");
  esp_now_channel = WiFi.channel();
  // Serial.print("Wi-Fi Channel: ");
  // Serial.println(esp_now_channel);

  // Serial.println("");
  // Serial.print("From MAC: ");
  // for (int i = 0; i < 6; i++) {
  //   Serial.printf("%02X", info->src_addr[i]);
  //   if (i < 5) Serial.print(":");
  // }
  // Serial.println();
  memcpy(lastTxMAC, info->src_addr, 6);
  for (int i = 0; i < 6; i++) {
    if (i > 0) Serial.print(":");
    if (lastTxMAC[i] < 0x10) Serial.print("0");
    Serial.print(lastTxMAC[i], HEX);
  }
  Serial.println();

  // Serial.print("Data length: ");
  // Serial.println(len);

  esp_now_data = "";
  for (int i = 0; i < len; i++) {
    esp_now_data += (char)incomingData[i];
  }
  // Serial.print("Message: ");
  // Serial.println(esp_now_data);
  // Serial.println(packet.json);
  // Serial.println(packet.seq);

  esp_now_received = true;

  // if (!esp_now_is_peer_exist(info->src_addr)) {
  //   esp_now_peer_info_t peerInfo = {};
  //   memcpy(peerInfo.peer_addr, info->src_addr, 6);
  //   peerInfo.channel = 0;   // use same WiFi channel
  //   peerInfo.encrypt = false;
  //   esp_now_add_peer(&peerInfo);
  //   Serial.println("TX peer added for ACK");
  // }


  // Send ACK
  // const char *ack = "{\"ack\":\"OK\"}";
  // esp_err_t result = esp_now_send(info->src_addr, (uint8_t*)ack, strlen(ack));
  // if (result == ESP_OK) {
  //   Serial.println("ACK send request queued");
  // } else {
  //   Serial.printf("ACK send failed: %d\n", result);
  // }

}

void OnDataSent(const wifi_tx_info_t *info, esp_now_send_status_t status) {
  Serial.print("ACK Sent To: ");
  // Serial.print("Send Status: ");

  if (info != nullptr) {
    // Print MAC (receiver’s MAC address is in info->peer_addr)
    for (int i = 0; i < 6; i++) {
      Serial.printf("%02X", info->des_addr[i]);
      if (i < 5) Serial.print(":");
    }
  } else {
    Serial.print("UNKNOWN");
  }

  Serial.print(" -> ");
  Serial.println(status == ESP_NOW_SEND_SUCCESS ? "Success" : "Fail");
}



void setup_esp_now(){
  // WiFi.mode(WIFI_STA);
  // delay(100);
  // Init ESP-NOW
  if (esp_now_init() != ESP_OK) {
    Serial.println("Error initializing ESP-NOW");
    return;
  }

  // Register callback
  esp_now_register_recv_cb(OnDataRecv);
  esp_now_register_send_cb(OnDataSent);

  Serial.println("ESP-NOW Ready.");
}