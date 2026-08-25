#include "mqtt.h"

#include "config.h"
#include "device_id.h"
#include "Wifi_connect.h"

#include <WiFi.h>
#include <PubSubClient.h>
#include <ArduinoJson.h>
#include "OTA.h"
#include "mbedtls/sha256.h"
#include <WiFiClientSecure.h>
#include "emqx_cert.h"

// WiFiClient wifiClient;
// PubSubClient mqttClient(wifiClient);

static WiFiClient mqttPlainClient;
static WiFiClientSecure mqttSecureClient;
static PubSubClient mqttPlain(mqttPlainClient);
static PubSubClient mqttSecure(mqttSecureClient);
static PubSubClient *mqttClient = &mqttPlain;

bool mqttConnected = false;
// static bool mqttTls = false;

String eventTopic;
String statusTopic;
String heartbeatTopic;
String responseTopic;

String cmdTopic;
String configTopic;

unsigned long lastReconnectAttempt = 0;
const unsigned long reconnectInterval = 5000;

// Generated internally
static String mqttPassword;

// Forward declarations
static void buildTopics();
static bool connectMQTT();

static void handleMQTTCommand(const String &message);
static void handleMQTTConfig(const String &message);


static void buildTopics()
{
    String base = "mes/" + String(device_type) + "/" + String(device_id);

    eventTopic     = base + "/event";
    statusTopic    = base + "/status";
    heartbeatTopic = base + "/heartbeat";
    responseTopic  = base + "/response";

    cmdTopic       = base + "/cmd";
    configTopic    = base + "/config";

    Serial.println("MQTT Topics");

    Serial.println(eventTopic);
    Serial.println(statusTopic);
    Serial.println(heartbeatTopic);
    Serial.println(responseTopic);
    Serial.println(cmdTopic);
    Serial.println(configTopic);
}

static void configureMQTTClient() {
//   mqttTls = (mqtt_port == 8883 || mqtt_port == 443);

  if (mqtt_ssl) {
    mqttSecureClient.setCACert(emqx_ca_cert);
    mqttSecureClient.setTimeout(3);
    mqttSecure.setServer(mqtt_server.c_str(), mqtt_port);
    mqttSecure.setCallback(mqttCallback);
    mqttSecure.setKeepAlive(30);
    mqttClient = &mqttSecure;
  } else {
    mqttPlainClient.setTimeout(3);
    mqttPlain.setServer(mqtt_server.c_str(), mqtt_port);
    mqttPlain.setCallback(mqttCallback);
    mqttPlain.setKeepAlive(30);
    mqttClient = &mqttPlain;
  }
}

void setupMQTT()
{
    buildTopics();

    mqttPassword = generateMQTTPassword(mqtt_username);
    // mqttPassword = "t6@ckN@b@2026";

    // mqttClient.setServer(
    //     mqtt_server.c_str(),
    //     mqtt_port);

    // mqttClient.setKeepAlive(mqtt_keepalive);

    // mqttClient.setCallback(mqttCallback);

    Serial.print("MQTT Password: ");
    Serial.println(mqttPassword);

    configureMQTTClient();

    Serial.println("MQTT Setup Completed");
}


static bool connectMQTT()
{
    Serial.println("Connecting MQTT...");

    String clientID = String(device_id);

    String willTopic = statusTopic;

    String willPayload =
        "{\"status\":\"offline\"}";

    bool ok = mqttClient->connect(
        clientID.c_str(),
        mqtt_username.c_str(),
        mqttPassword.c_str(),
        willTopic.c_str(),
        1,
        true,
        willPayload.c_str());
    // bool ok = mqttClient.connect(
    //     clientID.c_str());

    if (!ok)
    {
        Serial.printf(
            "MQTT Failed rc=%d\n",
            mqttClient->state());

        return false;
    }

    mqttConnected = true;

    mqttClient->subscribe(cmdTopic.c_str(),1);

    mqttClient->subscribe(configTopic.c_str(),1);

    Serial.println("MQTT Connected");

    String payload =
    "{\"status\":\"online\",\"firmware\":\"" + OTA_firmware + "\"}";

    mqttClient->publish(
        statusTopic.c_str(),
        payload.c_str(),
        true);      // retained

    return true;
}


void handleMQTTConnection()
{
    if (!wifiConnected)
    {
        mqttConnected = false;
        return;
    }

    if (!mqttClient->connected())
    {
        mqttConnected = false;

        if (millis() - lastReconnectAttempt >= reconnectInterval)
        {
            lastReconnectAttempt = millis();

            connectMQTT();
        }

        return;
    }

    mqttConnected = true;

    mqttClient->loop();
}


bool mqttPublish(
    MessageType type,
    const String &payload,
    bool retained)
{
    if (!mqttConnected)
        return false;

    const char *topic = nullptr;

    switch (type)
    {
        case EVENT:
            topic = eventTopic.c_str();
            break;

        case DEV_STATUS:
            topic = statusTopic.c_str();
            break;

        case HEARTBEAT:
            topic = heartbeatTopic.c_str();
            break;

        case RESPONSE:
            topic = responseTopic.c_str();
            break;

        default:
            return false;
    }

    bool ok = mqttClient->publish(
        topic,
        payload.c_str(),
        retained);

    if (!ok)
    {
        Serial.println("MQTT Publish Failed");
    }

    return ok;
}


void mqttCallback(
    char *topic,
    byte *payload,
    unsigned int length)
{
    String message;

    for (unsigned int i = 0; i < length; i++)
    {
        message += (char)payload[i];
    }

    Serial.println();
    Serial.println("========== MQTT RX ==========");
    Serial.print("Topic   : ");
    Serial.println(topic);

    Serial.print("Payload : ");
    Serial.println(message);
    Serial.println("=============================");

    String topicStr(topic);

    if (topicStr == cmdTopic)
    {
        handleMQTTCommand(message);
    }
    else if (topicStr == configTopic)
    {
        handleMQTTConfig(message);
    }
}


static void handleMQTTCommand(const String &message)
{
    StaticJsonDocument<512> doc;

    DeserializationError err =
        deserializeJson(doc, message);

    if (err)
    {
        Serial.println("Invalid Command JSON");
        return;
    }

    String cmd = doc["cmd"] | "";

    if (cmd == "reboot")
    {
        reboot = true;
        ESP.restart();
    }
    else if (cmd == "ota")
    {
        OTA_enable = true;
        execOTA();
    }
    else if (cmd == "ping")
    {
        mqttPublish(
            RESPONSE,
            "{\"status\":\"alive\"}");
    }
}


static void handleMQTTConfig(const String &message)
{
    StaticJsonDocument<512> doc;

    if (deserializeJson(doc, message))
    {
        Serial.println("Invalid Config JSON");
        return;
    }

    // if (doc.containsKey("running_time"))
    // {
    //     STANDBY_TIMER =
    //         doc["running_time"].as<uint64_t>() *
    //         1000000ULL;
    // }

    Serial.println("Configuration Updated");

    mqttPublish(
        RESPONSE,
        "{\"status\":\"config_updated\"}");
}


void disconnectMQTT()
{
    if (mqttClient->connected())
    {
        mqttClient->disconnect();
    }

    mqttConnected = false;
}


bool isMQTTConnected()
{
    return mqttClient->connected();
}


String generateMQTTPassword(const String &username)
{
    const char *SECRET_SALT = "Trassix@MitoX#2026!Secure";

    String input = username + SECRET_SALT;

    uint8_t hash[32];

    mbedtls_sha256(
        (const unsigned char *)input.c_str(),
        input.length(),
        hash,
        0);      // SHA-256

    String password;

    // First 6 bytes = 12 hex characters
    for (int i = 0; i < 6; i++)
    {
        char hex[3];
        sprintf(hex, "%02X", hash[i]);
        password += hex;
    }

    return password;
}


// String generateMQTTPassword()
// {
//     const char *SECRET = "M!toX2@2026#RFID";

//     MD5Builder md5;
//     md5.begin();
//     md5.add(SECRET);
//     md5.calculate();

//     String hash = md5.toString().substring(0, 16);
//     hash.toUpperCase();

//     return hash;
// }