#include "Settings.h"
#include "Secrets.h"
#include "Config.h"
#include <Preferences.h>

Settings settings;

static Preferences prefs;
static const char* NS = "funtoo";   // NVS namespace

void Settings::begin() {
    prefs.begin(NS, true);   // read-only

    // WiFi defaults to the compiled credentials so it works out of the box;
    // clearWiFi() blanks them to force the setup portal.
    ssid   = prefs.getString("ssid", WIFI_SSID);
    pass   = prefs.getString("pass", WIFI_PASSWORD);
    online = prefs.getBool("online", Config::ONLINE_MODE);

    endpoint  = prefs.getString("endpoint", AWS_IOT_ENDPOINT);
    pubTopic  = prefs.getString("pub",      AWS_IOT_PUBLISH_TOPIC);
    subTopic  = prefs.getString("sub",      AWS_IOT_SUBSCRIBE_TOPIC);
    thingName = prefs.getString("thing",    THINGNAME);
    deviceId  = prefs.getString("dev",      DEVICE_ID);

    certCA  = prefs.getString("ca",  AWS_CERT_CA);
    certCRT = prefs.getString("crt", AWS_CERT_CRT);
    certKey = prefs.getString("key", AWS_CERT_PRIVATE);

    prefs.end();
}

void Settings::save() {
    prefs.begin(NS, false);   // read-write

    prefs.putString("ssid", ssid);
    prefs.putString("pass", pass);
    prefs.putBool("online", online);

    prefs.putString("endpoint", endpoint);
    prefs.putString("pub",      pubTopic);
    prefs.putString("sub",      subTopic);
    prefs.putString("thing",    thingName);
    prefs.putString("dev",      deviceId);

    prefs.putString("ca",  certCA);
    prefs.putString("crt", certCRT);
    prefs.putString("key", certKey);

    prefs.end();
}

void Settings::clearWiFi() {
    prefs.begin(NS, false);
    prefs.putString("ssid", "");
    prefs.putString("pass", "");
    prefs.end();
    ssid = "";
    pass = "";
}
