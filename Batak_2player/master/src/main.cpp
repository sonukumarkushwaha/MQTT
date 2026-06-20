// ============================================================================
//  RS485 MASTER  -  ESP32 / PlatformIO   (master id = 0)
//
//  The master is the ONLY device on the cloud. It receives game commands over
//  AWS-IoT MQTT and drives the slaves over RS485, and forwards everything the
//  slaves report back up to MQTT.
//
//  MQTT command flow (topic: funtoo/boxing):
//    {"cmd":"start","node":2,"timer":20,"mode":1}  -> ARMS the start button;
//        on START press: RS485 start to node 2, and HOLD every other node for
//        the same timer (their lights go dark until timer ends or stop).
//    {"cmd":"start","all_node":N,"timer":20,"mode":1} -> ARMS start for the
//        FIRST N nodes (id order); on START press those N start and any
//        remaining nodes are HELD dark for the same timer.
//    {"cmd":"stop"} -> immediately stop ALL nodes (no button needed).
//    {"base_speed":500} -> push new base game speed to all slaves (config).
//
//  Every message a slave sends (ok / started / stopped / holding / status) is
//  re-published verbatim to MQTT.
//
//  Physical buttons still work: GPIO34=stop, GPIO0=status, GPIO39=hi, and
//  GPIO36=start (but start only fires once an MQTT start command has armed it).
// ============================================================================

#include <Arduino.h>
#include "Config.h"
#include "Rs485Transport.h"
#include "Protocol.h"
#include "MqttLink.h"
#include "Settings.h"
#include "Provisioning.h"

// --- Object graph ----------------------------------------------------------
static Rs485Transport rs485;
static Protocol       protocol(rs485);
static MqttLink       mqtt;

// Runtime mode (loaded from Settings). g_provisioning => setup-portal mode.
static bool g_online       = true;
static bool g_provisioning = false;

// --- Ack tracking (set by onSlaveMessage; read by reliable-send loops) ------
static int g_startedFrom = -1;
static int g_stoppedFrom = -1;
static int g_heldFrom    = -1;

// --- A start command from MQTT, waiting for the START button ----------------
struct PendingStart {
    bool     armed   = false;
    bool     byCount = false; // true: start the first `count` nodes, hold rest.
                              // false: start the single `node`, hold all others.
    int      count   = 0;     // when byCount  (from "all_node": N)
    uint8_t  node    = 0;     // when !byCount (from "node": X)
    uint16_t timer   = 0;
    uint8_t  mode    = 1;
};
static PendingStart g_pending;

// --- Flags set in the MQTT callback, acted on in loop() ---------------------
//  (The callback must not do RS485 / publish — PubSubClient isn't re-entrant.)
static volatile bool g_stopReq = false;
static volatile bool g_baseReq = false;
static long g_newBase   = Config::DEFAULT_BASE_SPEED;
static long g_baseSpeed = Config::DEFAULT_BASE_SPEED;

// Read a JSON number that may arrive as a number OR a quoted string.
static long jnum(JsonVariantConst v, long def) {
    if (v.isNull()) return def;
    if (v.is<const char*>()) { const char* s = v.as<const char*>(); return s ? atol(s) : def; }
    return v.as<long>();
}

// ---------------------------------------------------------------------------
//  A reply/report received FROM a slave. Note the ack, log it, and forward it
//  verbatim to the cloud. (Runs from protocol.poll() in loop / reliable-send
//  loops — never inside the MQTT callback — so publishing here is safe.)
// ---------------------------------------------------------------------------
static void onSlaveMessage(const JsonDocument& doc) {
    digitalWrite(Config::STATUS_LED_PIN, HIGH);

    const char* cmd = doc["cmd"] | "";

    if (strcmp(cmd, "ok") == 0) {
        Serial.printf("  -> node %d is PRESENT (ok)\n", doc["from"] | -1);
    } else if (strcmp(cmd, "started") == 0) {
        g_startedFrom = doc["from"] | -1;
        Serial.printf("  -> node %d STARTED (timer=%d)\n",
                      g_startedFrom, doc["timer"] | 0);
    } else if (strcmp(cmd, "stopped") == 0) {
        g_stoppedFrom = doc["from"] | -1;
        Serial.printf("  -> node %d STOPPED (ack)\n", g_stoppedFrom);
    } else if (strcmp(cmd, "holding") == 0) {
        g_heldFrom = doc["from"] | -1;
        Serial.printf("  -> node %d HOLDING (ack)\n", g_heldFrom);
    } else if (strcmp(cmd, "status") == 0) {
        Serial.printf("  -> STATUS node %d : timer=%d score=%d lastPin=%d\n",
                      doc["node"] | -1, doc["timer"] | 0,
                      doc["score"] | 0, doc["pin"] | -1);
    } else {
        Serial.printf("  -> message from node %d (cmd='%s')\n", doc["node"] | -1, cmd);
    }

    // Forward whatever the node said, unchanged, to the cloud (online only).
    if (g_online) {
        String out;
        serializeJson(doc, out);
        mqtt.publish(out);
    }

    digitalWrite(Config::STATUS_LED_PIN, LOW);
}

// ---------------------------------------------------------------------------
//  Send one command to every slave, one-by-one, listening REPLY_WINDOW_MS
//  after each. kind: 0 = hi, 2 = status. (start/stop/hold use reliable sends.)
// ---------------------------------------------------------------------------
static void sendToAllSlaves(int kind) {
    for (int i = 0; i < Config::SLAVE_COUNT; ++i) {
        uint8_t node = Config::SLAVE_NODE_IDS[i];
        switch (kind) {
            case 0: protocol.sendHello(node);  break;
            case 2: protocol.sendStatus(node); break;
        }
        uint32_t t0 = millis();
        while (millis() - t0 < Config::REPLY_WINDOW_MS) protocol.poll();
    }
}

// ---------------------------------------------------------------------------
//  Reliable commands. A slave busy transmitting a status push can miss a
//  one-shot frame (half-duplex). So we resend and wait for the slave's ack,
//  retrying until it confirms or we run out of attempts.
// ---------------------------------------------------------------------------
static bool startNodeReliable(uint8_t node, uint16_t timer, uint8_t mode) {
    for (int attempt = 1; attempt <= Config::START_MAX_RETRIES; ++attempt) {
        g_startedFrom = -1;
        protocol.sendStart(node, timer, mode);
        uint32_t t0 = millis();
        while (millis() - t0 < Config::START_ACK_WAIT_MS) {
            protocol.poll();
            if (g_startedFrom == (int)node) {
                Serial.printf("[START] node %d acked (try %d)\n", node, attempt);
                return true;
            }
        }
    }
    Serial.printf("[START] node %d NO ACK after %d tries\n", node, Config::START_MAX_RETRIES);
    return false;
}

static bool holdNodeReliable(uint8_t node, uint16_t timer) {
    for (int attempt = 1; attempt <= Config::HOLD_MAX_RETRIES; ++attempt) {
        g_heldFrom = -1;
        protocol.sendHold(node, timer);
        uint32_t t0 = millis();
        while (millis() - t0 < Config::HOLD_ACK_WAIT_MS) {
            protocol.poll();
            if (g_heldFrom == (int)node) {
                Serial.printf("[HOLD] node %d acked (try %d)\n", node, attempt);
                return true;
            }
        }
    }
    Serial.printf("[HOLD] node %d NO ACK after %d tries\n", node, Config::HOLD_MAX_RETRIES);
    return false;
}

static bool stopNodeReliable(uint8_t node) {
    for (int attempt = 1; attempt <= Config::STOP_MAX_RETRIES; ++attempt) {
        g_stoppedFrom = -1;
        protocol.sendStop(node);
        uint32_t t0 = millis();
        while (millis() - t0 < Config::STOP_ACK_WAIT_MS) {
            protocol.poll();
            if (g_stoppedFrom == (int)node) {
                Serial.printf("[STOP] node %d acked (try %d)\n", node, attempt);
                return true;
            }
        }
    }
    Serial.printf("[STOP] node %d NO ACK after %d tries\n", node, Config::STOP_MAX_RETRIES);
    return false;
}

// ---------------------------------------------------------------------------
//  Push the current base speed to every slave (best-effort; slaves are idle).
// ---------------------------------------------------------------------------
static void sendConfigAll(long base) {
    for (int i = 0; i < Config::SLAVE_COUNT; ++i) {
        protocol.sendConfig(Config::SLAVE_NODE_IDS[i], base);
        uint32_t t0 = millis();
        while (millis() - t0 < Config::REPLY_WINDOW_MS) protocol.poll();
    }
    JsonDocument d; d["event"] = "config"; d["base"] = base;
    String s; serializeJson(d, s); mqtt.publish(s);
}

// ---------------------------------------------------------------------------
//  Execute the start command that MQTT armed (called on START press).
// ---------------------------------------------------------------------------
static void executePendingStart() {
    PendingStart p = g_pending;
    g_pending.armed = false;

    if (p.byCount) {
        // Start the first `count` nodes (id order); HOLD the remaining ones.
        Serial.printf("[START] first %d node(s), HOLD the rest\n", p.count);
        for (int i = 0; i < Config::SLAVE_COUNT; ++i) {
            uint8_t n = Config::SLAVE_NODE_IDS[i];
            if (i < p.count) startNodeReliable(n, p.timer, p.mode);
            else             holdNodeReliable(n, p.timer);
        }
    } else {
        // Start exactly node `node`; HOLD all the others.
        Serial.printf("[START] node %u, HOLD others\n", p.node);
        startNodeReliable(p.node, p.timer, p.mode);
        for (int i = 0; i < Config::SLAVE_COUNT; ++i) {
            uint8_t n = Config::SLAVE_NODE_IDS[i];
            if (n != p.node) holdNodeReliable(n, p.timer);
        }
    }

    JsonDocument d;
    d["event"] = "started";
    if (p.byCount) d["all_node"] = p.count; else d["node"] = p.node;
    d["timer"] = p.timer;
    d["mode"]  = p.mode;
    String s; serializeJson(d, s); mqtt.publish(s);
}

static void doStopAll() {
    for (int i = 0; i < Config::SLAVE_COUNT; ++i)
        stopNodeReliable(Config::SLAVE_NODE_IDS[i]);
    g_pending.armed = false;
    if (g_online) mqtt.publish(String("{\"event\":\"stopped\"}"));
}

// OFFLINE start: button starts EVERY node with the default timer/mode.
static void startAllDefault() {
    Serial.println(F("[BTN] START (offline) -> all nodes"));
    for (int i = 0; i < Config::SLAVE_COUNT; ++i)
        startNodeReliable(Config::SLAVE_NODE_IDS[i],
                          Config::DEFAULT_TIMER, Config::DEFAULT_MODE);
}

// ---------------------------------------------------------------------------
//  MQTT command callback. CHEAP ONLY: stash state/flags; loop() does the work.
// ---------------------------------------------------------------------------
static void onMqttCommand(const JsonDocument& doc) {
    const char* cmd = doc["cmd"] | "";

    if (strcmp(cmd, "start") == 0) {
        if (!doc["all_node"].isNull()) {
            // Start the first N nodes (id order); the rest get held.
            int n = (int)jnum(doc["all_node"], Config::SLAVE_COUNT);
            if (n < 1)                  n = 1;
            if (n > Config::SLAVE_COUNT) n = Config::SLAVE_COUNT;
            g_pending.byCount = true;
            g_pending.count   = n;
        } else {
            g_pending.byCount = false;
            g_pending.node    = (uint8_t)jnum(doc["node"], 0);
        }
        // Use the MQTT timer/mode if given; otherwise fall back to defaults.
        g_pending.timer = (uint16_t)jnum(doc["timer"], Config::DEFAULT_TIMER);
        g_pending.mode  = (uint8_t) jnum(doc["mode"],  Config::DEFAULT_MODE);
        g_pending.armed = true;
        Serial.printf("[MQTT] start armed (timer=%u mode=%u) -> press START\n",
                      g_pending.timer, g_pending.mode);

    } else if (strcmp(cmd, "stop") == 0) {
        g_stopReq = true;   // handled in loop()
    }

    // base_speed can arrive on its own or alongside any message.
    if (!doc["base_speed"].isNull()) {
        long v = jnum(doc["base_speed"], -1);
        if (v > 0) { g_newBase = v; g_baseReq = true; }
    }
}

// ---------------------------------------------------------------------------
//  Active-LOW button with debounce. Returns true ONCE on each fresh press.
// ---------------------------------------------------------------------------
static bool buttonPressed(int pin, bool& last, uint32_t& lastChangeMs) {
    bool pressed = (digitalRead(pin) == LOW);
    if (pressed != last && (millis() - lastChangeMs) > 50) {
        lastChangeMs = millis();
        last         = pressed;
        return pressed;
    }
    return false;
}

// ---------------------------------------------------------------------------
//  Serial test driver: hi <n> | start <n> <timer> <mode> | stop <n> | status <n>
// ---------------------------------------------------------------------------
static void handleSerialConsole() {
    if (!Serial.available()) return;

    String line = Serial.readStringUntil('\n');
    line.trim();
    if (line.length() == 0) return;

    int s1 = line.indexOf(' ');
    String verb = (s1 < 0) ? line : line.substring(0, s1);
    String rest = (s1 < 0) ? ""   : line.substring(s1 + 1);
    rest.trim();
    int s2 = rest.indexOf(' ');
    String a1 = (s2 < 0) ? rest : rest.substring(0, s2);
    String r2 = (s2 < 0) ? ""   : rest.substring(s2 + 1);
    r2.trim();
    int s3 = r2.indexOf(' ');
    String a2 = (s3 < 0) ? r2 : r2.substring(0, s3);
    String a3 = (s3 < 0) ? "" : r2.substring(s3 + 1);

    if (verb == "hi") {
        protocol.sendHello(a1.toInt());
    } else if (verb == "start") {
        uint8_t mode = (a3.length() > 0) ? a3.toInt() : 1;
        startNodeReliable(a1.toInt(), a2.toInt(), mode);
    } else if (verb == "stop") {
        stopNodeReliable(a1.toInt());
    } else if (verb == "status") {
        protocol.sendStatus(a1.toInt());
    } else {
        Serial.println(F("Commands: hi <node> | start <node> <timer> <mode> | stop <node> | status <node>"));
    }
}

// ---------------------------------------------------------------------------
//  Hold the provisioning button (GPIO35) PROVISION_HOLD_MS to wipe the saved
//  WiFi credentials and reboot into the "funtoo_setup" config hotspot.
// ---------------------------------------------------------------------------
static void checkProvisionButton() {
    static bool     counting = false;
    static uint32_t since    = 0;

    bool down = (digitalRead(Config::PROVISION_BTN_PIN) == LOW);   // active-LOW
    if (down) {
        if (!counting) { counting = true; since = millis(); }
        else if (millis() - since >= Config::PROVISION_HOLD_MS) {
            Serial.println(F("[PROV] button held -> clearing WiFi, rebooting to setup"));
            settings.clearWiFi();
            delay(200);
            ESP.restart();
        }
    } else {
        counting = false;
    }
}

// ---------------------------------------------------------------------------
void setup() {
    Serial.begin(Config::DEBUG_BAUD);
    delay(200);

    settings.begin();
    pinMode(Config::PROVISION_BTN_PIN, INPUT);   // external pull-up (GPIO35)

    // No saved WiFi -> come up as the setup hotspot instead of running.
    if (!settings.hasWiFi()) {
        g_provisioning = true;
        provisioning.start();
        return;
    }

    g_online = settings.online;

    pinMode(Config::STATUS_LED_PIN, OUTPUT);
    digitalWrite(Config::STATUS_LED_PIN, LOW);
    pinMode(Config::BTN_HELLO_PIN,  INPUT);
    pinMode(Config::BTN_START_PIN,  INPUT);
    pinMode(Config::BTN_STOP_PIN,   INPUT);
    pinMode(Config::BTN_STATUS_PIN, INPUT_PULLUP);

    protocol.begin();
    protocol.onMessage(onSlaveMessage);

    if (g_online) {
        mqtt.begin(onMqttCommand);
        Serial.println(F("\n=== RS485 MASTER (id 0) — ONLINE (MQTT) ==="));
        Serial.println(F("MQTT arms START; buttons: 36=start 39=stop 0=status 34=hi"));
    } else {
        Serial.println(F("\n=== RS485 MASTER (id 0) — OFFLINE (buttons only) ==="));
        Serial.println(F("Buttons: 36=start(all) 39=stop 0=status 34=hi"));
    }
    Serial.println(F("(hold GPIO35 5s -> WiFi setup hotspot)"));
}

// ---------------------------------------------------------------------------
void loop() {
    if (g_provisioning) {      // setup hotspot mode: only serve the portal
        provisioning.loop();
        return;
    }

    checkProvisionButton();    // GPIO35 hold 5s -> WiFi setup

    if (g_online) {
        mqtt.loop();   // keep WiFi+MQTT alive, pump inbound commands

        // WiFi failed every retry -> drop into the setup portal so the
        // operator can fix the credentials (saved ones are kept, pre-filled).
        if (mqtt.wifiGaveUp()) {
            Serial.println(F("[WiFi] retries exhausted -> entering setup portal"));
            g_provisioning = true;
            provisioning.start();
            return;
        }

        // Deferred MQTT actions (done here, NOT in the MQTT callback).
        if (g_stopReq) {
            g_stopReq = false;
            Serial.println(F("[MQTT] STOP -> all nodes"));
            doStopAll();
        }
        if (g_baseReq) {
            g_baseReq   = false;
            g_baseSpeed = g_newBase;
            Serial.printf("[MQTT] base_speed=%ld -> slaves\n", g_baseSpeed);
            sendConfigAll(g_baseSpeed);
        }
    }

    protocol.poll();   // drain RS485, dispatch + forward slave reports

    static bool     lH = false, lS = false, lP = false, lT = false;
    static uint32_t mH = 0,     mS = 0,     mP = 0,     mT = 0;

    if (buttonPressed(Config::BTN_HELLO_PIN, lH, mH)) {
        Serial.println(F("[BTN] HELLO -> all slaves"));
        sendToAllSlaves(0);
    }
    if (buttonPressed(Config::BTN_START_PIN, lS, mS)) {
        if (g_online) {
            if (g_pending.armed) {
                Serial.println(F("[BTN] START (armed by MQTT)"));
                executePendingStart();
            } else {
                Serial.println(F("[BTN] START ignored - waiting for MQTT command"));
            }
        } else {
            startAllDefault();                 // offline: start every node
        }
    }
    if (buttonPressed(Config::BTN_STOP_PIN, lP, mP)) {
        Serial.println(F("[BTN] STOP -> all slaves"));
        doStopAll();
    }
    if (buttonPressed(Config::BTN_STATUS_PIN, lT, mT)) {
        Serial.println(F("[BTN] STATUS -> all slaves"));
        sendToAllSlaves(2);
    }

    handleSerialConsole();
}
