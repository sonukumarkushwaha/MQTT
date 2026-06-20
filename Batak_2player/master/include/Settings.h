#pragma once
// ============================================================================
//  Settings  -  Persistent (NVS) configuration for the MASTER.
//
//  Holds everything the setup portal can change: WiFi credentials, online/
//  offline mode, and all the AWS-IoT / MQTT details (endpoint, topics,
//  thing/device names, and the three certificates). Values are loaded at boot
//  and fall back to the compiled defaults in Secrets.h / Config.h when unset.
// ============================================================================

#include <Arduino.h>

class Settings {
public:
    void begin();        // load from NVS (defaults if missing)
    void save();         // persist all current fields
    void clearWiFi();    // wipe ssid/pass -> next boot enters provisioning
    bool hasWiFi() const { return ssid.length() > 0; }

    // --- WiFi + mode -----------------------------------------------------
    String ssid;
    String pass;
    bool   online = true;

    // --- AWS IoT / MQTT --------------------------------------------------
    String endpoint;
    String pubTopic;
    String subTopic;
    String thingName;
    String deviceId;
    String certCA;
    String certCRT;
    String certKey;
};

extern Settings settings;   // single global instance
