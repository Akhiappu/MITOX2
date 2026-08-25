#ifndef MQTT_H
#define MQTT_H

#include <Arduino.h>
#include <PubSubClient.h>

enum MessageType
{
    EVENT,
    DEV_STATUS,
    HEARTBEAT,
    RESPONSE
};

extern bool mqttConnected;

// MQTT Configuration (Loaded from S3)
extern String mqtt_server;
extern uint16_t mqtt_port;
extern String mqtt_username;
extern String mqtt_password;
extern bool mqtt_ssl;
extern uint16_t mqtt_keepalive;

// MQTT Topics
extern String eventTopic;
extern String statusTopic;
extern String heartbeatTopic;
extern String responseTopic;

extern String cmdTopic;
extern String configTopic;

// Initialize MQTT after S3 configuration is loaded
void setupMQTT();

// Call continuously from loop()
void handleMQTTConnection();

// Generic publish function
bool mqttPublish(
    MessageType type,
    const String &payload,
    bool retained = false);

// Optional overload with QoS (future-proof)
bool mqttPublish(
    MessageType type,
    const String &payload,
    bool retained,
    uint8_t qos);

// Subscribe callback
void mqttCallback(
    char *topic,
    byte *payload,
    unsigned int length);

// Disconnect MQTT manually
void disconnectMQTT();

// Returns true if broker connection is alive
bool isMQTTConnected();

//Generates the mqtt password
String generateMQTTPassword(const String &username);

#endif