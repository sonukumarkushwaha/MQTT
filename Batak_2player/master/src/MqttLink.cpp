#include "MqttLink.h"
#include "Settings.h"
#include "Config.h"

#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <PubSubClient.h>
#include <HTTPClient.h>
#include <Update.h>
#include <time.h>

// ---------------------------------------------------------------------------
//  File-local state (single MQTT link on the master).
// ---------------------------------------------------------------------------
static WiFiClientSecure       s_net;
static PubSubClient           s_client(s_net);
static MqttLink::CommandHandler s_handler = nullptr;

static const unsigned long WIFI_RETRY_MS = 5000;
static const unsigned long MQTT_RETRY_MS = 5000;
static unsigned long s_wifiTimer = 0;
static unsigned long s_mqttTimer = 0;
static int  s_wifiTries  = 0;       // consecutive failed WiFi attempts
static bool s_wifiGaveUp = false;   // hit WIFI_MAX_RETRIES -> ask for portal

// OTA topics (per-device), built from settings.deviceId at begin().
static String s_otaTopic;        // devices/<id>/ota         (firmware push)
static String s_otaStatusTopic;  // devices/<id>/ota/status  (progress)
static String s_connectTopic;    // devices/<id>/connect     (online announce)
static int    s_otaId = 0;

// AWS IoT validates the server certificate against the clock, so we must have
// real time before the TLS handshake. Sync it over NTP (non-blocking).
static bool s_ntpStarted = false;
static bool s_timeOk     = false;

static bool timeReady() {
    if (s_timeOk) return true;
    if (time(nullptr) > 1700000000) {   // ~2023+, i.e. clock has been set
        s_timeOk = true;
        Serial.println(F("[NTP] time synced"));
    }
    return s_timeOk;
}

// ---------------------------------------------------------------------------
//  OTA — pushed via MQTT on devices/<id>/ota as
//        {"otaId":N,"firmwareUrl":"https://...","version":"x.y.z"}
//  Progress is reported on devices/<id>/ota/status. Blocking by design: it
//  downloads, flashes, and reboots.
// ---------------------------------------------------------------------------
static void publishOtaStatus(const char* status, int progress) {
    JsonDocument d;
    d["otaId"]    = s_otaId;
    d["status"]   = status;
    d["progress"] = progress;
    String s; serializeJson(d, s);
    s_client.publish(s_otaStatusTopic.c_str(), s.c_str());
}

static void performOTA(const String& url) {
    Serial.println(F("[OTA] starting"));
    publishOtaStatus("downloading", 0);

    WiFiClientSecure otaClient;
    otaClient.setInsecure();          // firmware host TLS not pinned

    HTTPClient http;
    if (!http.begin(otaClient, url)) { publishOtaStatus("failed", 0); return; }

    int code = http.GET();
    if (code != HTTP_CODE_OK) {
        Serial.printf("[OTA] HTTP %d\n", code);
        publishOtaStatus("failed", 0);
        http.end();
        return;
    }

    int contentLength = http.getSize();
    if (contentLength <= 0 || !Update.begin(contentLength)) {
        publishOtaStatus("failed", 0);
        http.end();
        return;
    }

    WiFiClient* stream = http.getStreamPtr();
    uint8_t buff[1024];
    int written = 0, lastPct = 0;

    while (http.connected() && written < contentLength) {
        size_t avail = stream->available();
        if (avail) {
            int n = stream->readBytes(buff, min((int)avail, (int)sizeof(buff)));
            Update.write(buff, n);
            written += n;
            int pct = (written * 100) / contentLength;
            if (pct - lastPct >= 10) { publishOtaStatus("downloading", pct); lastPct = pct; }
        }
        delay(1);
    }

    publishOtaStatus("flashing", 99);
    if (Update.end() && Update.isFinished()) {
        publishOtaStatus("completed", 100);
        Serial.println(F("[OTA] done -> reboot"));
        delay(1000);
        ESP.restart();
    } else {
        Serial.printf("[OTA] Update error %d\n", Update.getError());
        publishOtaStatus("failed", lastPct);
    }
    http.end();
}

static void handleOta(byte* payload, unsigned int length) {
    JsonDocument d;
    if (deserializeJson(d, payload, length)) { Serial.println(F("[OTA] bad JSON")); return; }

    s_otaId        = d["otaId"] | 0;
    String url     = d["firmwareUrl"] | "";
    String version = d["version"]     | "";

    if (version == Config::FIRMWARE_VERSION) {   // already on this version
        publishOtaStatus("completed", 100);
        return;
    }
    if (url.length()) performOTA(url);
}

// ---------------------------------------------------------------------------
//  Inbound MQTT message. OTA topic -> OTA; everything else -> JSON to handler.
//  Runs inside s_client.loop(); the handler only stashes state (see header).
// ---------------------------------------------------------------------------
static void mqttCallback(char* topic, byte* payload, unsigned int length) {
    if (s_otaTopic.length() && s_otaTopic == topic) {
        handleOta(payload, length);
        return;
    }

    JsonDocument doc;
    DeserializationError err = deserializeJson(doc, payload, length);
    if (err) {
        Serial.print(F("[MQTT] JSON parse error: "));
        Serial.println(err.c_str());
        return;
    }
    if (s_handler) s_handler(doc);
}

// ---------------------------------------------------------------------------
void MqttLink::begin(CommandHandler handler) {
    s_handler = handler;

    s_otaTopic       = "devices/" + settings.deviceId + "/ota";
    s_otaStatusTopic = "devices/" + settings.deviceId + "/ota/status";
    s_connectTopic   = "devices/" + settings.deviceId + "/connect";

    WiFi.mode(WIFI_STA);

    // Certs/endpoint come from saved Settings (which default to Secrets.h).
    // These Strings live in the global `settings`, so the pointers stay valid.
    s_net.setCACert(settings.certCA.c_str());
    s_net.setCertificate(settings.certCRT.c_str());
    s_net.setPrivateKey(settings.certKey.c_str());

    s_client.setServer(settings.endpoint.c_str(), 8883);
    s_client.setBufferSize(2048);
    s_client.setCallback(mqttCallback);
}

void MqttLink::connectWiFi() {
    if (WiFi.status() == WL_CONNECTED) { s_wifiTries = 0; return; }
    if (s_wifiGaveUp) return;

    // Give the current attempt its full window to associate before deciding
    // it failed. (On the very first call s_wifiTimer == 0 -> try immediately.)
    if (s_wifiTimer != 0 && millis() - s_wifiTimer < WIFI_RETRY_MS) return;

    if (s_wifiTries >= Config::WIFI_MAX_RETRIES) {
        Serial.printf("[WiFi] no connection after %d tries -> setup portal\n",
                      Config::WIFI_MAX_RETRIES);
        s_wifiGaveUp = true;
        return;
    }

    s_wifiTimer = millis();
    s_wifiTries++;

    // Cancel any in-progress attempt FIRST. Without this the driver is still
    // in the "connecting" state and rejects the new connect with
    // ESP_ERR_WIFI_CONN ("sta is connecting, return error").
    WiFi.disconnect();

    Serial.printf("[WiFi] connecting to %s (try %d/%d)\n",
                  settings.ssid.c_str(), s_wifiTries, Config::WIFI_MAX_RETRIES);
    WiFi.begin(settings.ssid.c_str(), settings.pass.c_str());
}

bool MqttLink::wifiGaveUp() { return s_wifiGaveUp; }

void MqttLink::connectMQTT() {
    if (WiFi.status() != WL_CONNECTED) return;
    if (s_client.connected()) return;

    // Make sure the clock is set (needed for TLS cert validation) before we try.
    if (!s_ntpStarted) {
        configTime(0, 0, "pool.ntp.org", "time.nist.gov");
        s_ntpStarted = true;
    }
    if (!timeReady()) return;   // wait for NTP; retry next loop

    if (millis() - s_mqttTimer < MQTT_RETRY_MS) return;
    s_mqttTimer = millis();

    Serial.println(F("[MQTT] connecting..."));
    if (s_client.connect(settings.thingName.c_str())) {
        Serial.println(F("[MQTT] connected"));
        s_client.subscribe(settings.subTopic.c_str());   // game commands
        s_client.subscribe(s_otaTopic.c_str());           // firmware pushes

        // Announce we're online + report current firmware version.
        JsonDocument d;
        d["status"]  = "online";
        d["version"] = Config::FIRMWARE_VERSION;
        String s; serializeJson(d, s);
        s_client.publish(s_connectTopic.c_str(), s.c_str());
    } else {
        Serial.print(F("[MQTT] connect failed, rc="));
        Serial.println(s_client.state());
    }
}

void MqttLink::loop() {
    connectWiFi();
    connectMQTT();
    if (s_client.connected()) s_client.loop();
}

bool MqttLink::connected() {
    return s_client.connected();
}

bool MqttLink::publish(const String& json) {
    if (!s_client.connected()) return false;
    return s_client.publish(settings.pubTopic.c_str(), json.c_str());
}
