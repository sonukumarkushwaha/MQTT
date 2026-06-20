// ============================================================================
//  RS485 SLAVE  -  Reactometer game node (ESP32 / PlatformIO)
//
//  Idle until the master sends commands over RS485 (start/stop come from the
//  bus ONLY — there is no local start button). Acts only on messages whose
//  "node" matches this board's NODE_ID.
//
//      {"cmd":"hi","from":0,"node":N}                      -> reply {"cmd":"ok","from":N}
//      {"cmd":"start","from":0,"node":N,"timer":T,"mode":M}-> start game; reply "started"
//      {"cmd":"stop","from":0,"node":N}                    -> end game (game over)
//      {"cmd":"status","from":0,"node":N}                  -> reply current status
//
//  During a game the slave ALSO pushes its status to the master whenever the
//  score changes (and once when the game ends), without being polled. Each
//  node staggers that push by (id * PUSH_STAGGER_MS) so two players don't
//  collide on the half-duplex bus.
//
//      status -> {"cmd":"status","node":N,"timer":<t>,"score":<s>,"pin":<last>}
//
//  Set NODE_ID per board in include/Config.h  (#define NODE_ID 1 / 2 / ...).
// ============================================================================

#include <Arduino.h>
#include "Config.h"
#include "Rs485Transport.h"
#include "GameNode.h"
#include "Protocol.h"

// --- Object graph ----------------------------------------------------------
static Rs485Transport rs485;
static GameNode       node;
static Protocol       protocol(rs485, node);

// ---------------------------------------------------------------------------
//  React to a command addressed to THIS node.
// ---------------------------------------------------------------------------
static void onCommand(const char* cmd, const JsonDocument& doc) {
    if (strcmp(cmd, "hi") == 0) {
        Serial.println(F("HI received -> replying ok"));
        protocol.sendOk();

    } else if (strcmp(cmd, "start") == 0) {
        uint16_t timer = doc["timer"] | 0;
        uint8_t  mode  = doc["mode"]  | 1;
        node.start(timer, mode);
        Serial.printf("START mode=%u timer=%us\n", mode, timer);
        protocol.sendStarted(timer);

    } else if (strcmp(cmd, "hold") == 0) {
        uint16_t timer = doc["timer"] | 0;
        node.hold(timer);
        Serial.printf("HOLD (timer=%us) -> lights off\n", timer);
        protocol.sendHolding();          // ack so the master knows it landed

    } else if (strcmp(cmd, "stop") == 0) {
        node.stop();
        Serial.println(F("STOP -> game over"));
        protocol.sendStopped();          // ack so the master knows it landed

    } else if (strcmp(cmd, "config") == 0) {
        uint32_t base = doc["base"] | 0;
        node.setBaseSpeed(base);
        Serial.printf("CONFIG base_speed=%u\n", base);

    } else if (strcmp(cmd, "status") == 0) {
        protocol.sendStatus();

    } else {
        Serial.printf("Unknown cmd: '%s'\n", cmd);
    }
}

// ---------------------------------------------------------------------------
//  Local STOP button (GPIO34, active-LOW, debounced). Ends the current game on
//  this board directly — same effect as a "stop" command from the master.
// ---------------------------------------------------------------------------
static void handleStopButton() {
    static bool     last = false;
    static uint32_t lastChangeMs = 0;

    bool pressed = (digitalRead(Config::BTN_STOP_PIN) == LOW);
    if (pressed != last && (millis() - lastChangeMs) > 50) {
        lastChangeMs = millis();
        last         = pressed;
        if (pressed && node.isRunning()) {
            Serial.println(F("[BTN34] local STOP -> game over"));
            node.stop();
        }
    }
}

// ---------------------------------------------------------------------------
//  Bench-test helper: while NO game is running, print which switch is pressed
//  so you can verify the input wiring and the pin mapping. Prints only on
//  change to avoid spamming. (Has no effect during a game.)
// ---------------------------------------------------------------------------
static void debugInputsWhenIdle() {
    if (node.isRunning()) return;

    static uint32_t lastMs = 0;
    if (millis() - lastMs < 120) return;     // throttle the I2C scan
    lastMs = millis();

    static int lastPin = -2;
    int pin = node.pressedPin();
    if (pin != lastPin) {
        lastPin = pin;
        if (pin >= 0) Serial.printf("[INPUT] switch %d pressed\n", pin);
        else          Serial.println(F("[INPUT] (released)"));
    }
}

// ---------------------------------------------------------------------------
//  Autonomous status push: when the score changes during a game (or the game
//  ends), report to the master without waiting to be polled. Staggered by id.
// ---------------------------------------------------------------------------
static void pushStatusOnChange() {
    static long     lastScore  = -1;
    static bool     wasRunning = false;
    static bool     pending    = false;
    static uint32_t dueAt      = 0;

    bool running = node.isRunning();

    if (running && (long)node.score() != lastScore) {
        lastScore = node.score();
        pending   = true;
        dueAt     = millis() + (uint32_t)Config::kNodeId * Config::PUSH_STAGGER_MS;
    }
    if (wasRunning && !running) {        // game just ended -> one final report
        pending = true;
        dueAt   = millis() + (uint32_t)Config::kNodeId * Config::PUSH_STAGGER_MS;
    }
    wasRunning = running;
    if (!running && !pending) lastScore = -1;   // re-arm for the next game

    if (pending && millis() >= dueAt) {
        protocol.sendStatus();
        pending = false;
    }
}

// ---------------------------------------------------------------------------
void setup() {
    Serial.begin(Config::DEBUG_BAUD);
    delay(200);

    pinMode(Config::BTN_STOP_PIN, INPUT);   // external pull-up (GPIO34 input-only)

    node.begin();
    protocol.begin();
    protocol.onCommand(onCommand);

    Serial.printf("\n=== RS485 SLAVE  (NODE_ID=%u) ready — idle/listening ===\n",
                  Config::kNodeId);
}

// ---------------------------------------------------------------------------
void loop() {
    protocol.poll();         // 1) handle commands addressed to this node
    node.update();           // 2) run the game / idle animation (non-blocking)
    handleStopButton();      // 3) local stop button -> end game
    debugInputsWhenIdle();   // 4) bench test: print pressed switch while idle
    pushStatusOnChange();    // 5) report score changes to the master
}
