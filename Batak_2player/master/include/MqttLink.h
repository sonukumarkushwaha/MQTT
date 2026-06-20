#pragma once
// ============================================================================
//  MqttLink  -  WiFi + AWS IoT (MQTT) for the MASTER only.
//
//  Responsibilities:
//    * Keep WiFi and the TLS MQTT connection up (non-blocking reconnect).
//    * Parse every inbound message as JSON and hand it to a command handler.
//    * Publish JSON lines back to the cloud (node data + game events).
//
//  IMPORTANT: the command handler runs inside the MQTT client callback, so it
//  MUST be cheap — only stash state/flags. Do NOT do RS485 transactions or
//  publish from inside it (PubSubClient is not re-entrant). The main loop acts
//  on the stashed state.
// ============================================================================

#include <Arduino.h>
#include <ArduinoJson.h>

class MqttLink {
public:
    using CommandHandler = void (*)(const JsonDocument& doc);

    void begin(CommandHandler handler);
    void loop();                       // keep WiFi+MQTT alive; pump callbacks
    bool connected();
    bool publish(const String& json);  // -> AWS_IOT_PUBLISH_TOPIC

    // True once WiFi has failed WIFI_MAX_RETRIES times in a row. The main loop
    // watches this and switches into the setup portal.
    bool wifiGaveUp();

private:
    void connectWiFi();
    void connectMQTT();
};
