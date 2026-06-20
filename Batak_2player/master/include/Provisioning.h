#pragma once
// ============================================================================
//  Provisioning  -  Setup hotspot + web page for the MASTER.
//
//  start() brings up a "funtoo_setup" WiFi access point and serves a single
//  configuration page (WiFi ssid/pass, online/offline mode, and all the AWS
//  IoT / MQTT details incl. the three certificates). Saving persists to NVS
//  and reboots into normal operation. loop() must be called continuously
//  while in provisioning mode.
// ============================================================================

#include <Arduino.h>

class Provisioning {
public:
    void start();   // bring up the AP + web server (call once)
    void loop();    // service DNS + HTTP (call every loop)
};

extern Provisioning provisioning;
