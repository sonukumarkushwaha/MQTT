#pragma once
// ============================================================================
//  Config.h  -  Central place for ALL hardware / protocol settings.
//
//  Change a pin or a baud rate here ONLY.  Nothing else in the project should
//  hard-code these numbers.  This keeps future expansion painless.
// ============================================================================

#include <Arduino.h>

// ---------------------------------------------------------------------------
//  RS485 transceiver wiring (MAX485 / equivalent)
// ---------------------------------------------------------------------------
namespace Config {

// Half-duplex direction control. DE + RE are usually tied together:
//   LOW  = receive (listening)   <-- master idles here
//   HIGH = transmit
constexpr int  RS485_DE_RE_PIN = 4;

// We use EspSoftwareSerial (bit-banged UART) on these GPIOs. Any GPIO works.
constexpr int  RS485_RX_PIN    = 16;   // RO  -> ESP32 RX
constexpr int  RS485_TX_PIN    = 17;   // DI  -> ESP32 TX
constexpr int  RS485_UART_NUM  = 2;    // (unused with SoftwareSerial; kept for reference)
constexpr long RS485_BAUD      = 9600; // must match every slave

// Frame terminator. Every JSON message is sent as one line ending in '\n'.
constexpr char MSG_TERMINATOR  = '\n';

// Largest single JSON message we ever expect to send/receive (bytes).
constexpr size_t RX_BUFFER_SIZE = 256;

// ---------------------------------------------------------------------------
//  Bus addressing
// ---------------------------------------------------------------------------
//  This master's own id. Slaves are numbered 1..N; the master is 0.
constexpr uint8_t MASTER_ID = 0;

// ---------------------------------------------------------------------------
//  Operating mode  (compile-time — set here, then flash)
// ---------------------------------------------------------------------------
//  true  = ONLINE : WiFi + MQTT run the show. MQTT arms the START button and
//                   supplies which nodes / timer / mode. base_speed via MQTT.
//  false = OFFLINE: no WiFi/MQTT at all. Buttons run everything, like before:
//                   START -> start ALL nodes (DEFAULT_TIMER/DEFAULT_MODE),
//                   STOP -> stop all, STATUS -> poll all, HI -> ping all.
constexpr bool ONLINE_MODE = true;

//  Every slave NODE_ID present on the bus. On a button press the master sends
//  to each of these one-by-one and waits for a reply from each.
//  Add an entry here whenever you add another slave board.
constexpr uint8_t SLAVE_NODE_IDS[] = {1, 2};
constexpr int     SLAVE_COUNT = sizeof(SLAVE_NODE_IDS) / sizeof(SLAVE_NODE_IDS[0]);

//  DEFAULT timer/mode, used only when an MQTT start command doesn't include
//  them. A "timer"/"mode" sent over MQTT OVERRIDES these and is what gets sent
//  to the slaves.
//    mode 1 = one light at a time   2 = several at once   3 = mode 1 + penalty
constexpr uint16_t DEFAULT_TIMER = 30;   // seconds
constexpr uint8_t  DEFAULT_MODE  = 1;

//  After sending to a slave, how long to listen for its reply before moving
//  on to the next slave (milliseconds). This spacing keeps replies ordered by
//  id (node 1 answers, then node 2, ...) so there is no data clutter.
constexpr uint32_t REPLY_WINDOW_MS = 200;

//  Reliable START / STOP. A slave busy transmitting a status push can miss a
//  one-shot command (half-duplex), so the master resends and waits for the
//  slave's ack ({"started"} / {"stopped"}), up to *_MAX_RETRIES times. The
//  wait must comfortably exceed one push frame (~60 ms) so a retry lands idle.
constexpr uint32_t START_ACK_WAIT_MS = 150;
constexpr int      START_MAX_RETRIES = 8;
constexpr uint32_t STOP_ACK_WAIT_MS  = 150;
constexpr int      STOP_MAX_RETRIES  = 8;
constexpr uint32_t HOLD_ACK_WAIT_MS  = 150;   // hold the OTHER node(s) dark
constexpr int      HOLD_MAX_RETRIES  = 8;

//  Default game base-speed the master tells slaves to use until MQTT changes
//  it with {"base_speed":...}. Matches the slave's compiled default.
constexpr long DEFAULT_BASE_SPEED = 300;

// ---------------------------------------------------------------------------
//  Diagnostics / on-board indicators (kept from your original sketch)
// ---------------------------------------------------------------------------
constexpr int  STATUS_LED_PIN  = 2;    // blinks when a message arrives

// ---------------------------------------------------------------------------
//  Operator buttons — each fires ONE command to every slave on press.
//  All are active-LOW (button shorts the pin to GND when pressed).
//
//  IMPORTANT: GPIO 34, 36 and 39 are INPUT-ONLY pins and have NO internal
//  pull-up. You MUST add an external ~10k pull-up resistor to 3.3V on each of
//  those pins, or they float and trigger randomly. GPIO0 (BOOT) has a pull-up.
// ---------------------------------------------------------------------------
constexpr int  BTN_HELLO_PIN  = 34;    // "hi"     -> connection check
constexpr int  BTN_START_PIN  = 36;    // "start"  -> start each node's timer
constexpr int  BTN_STOP_PIN   = 39;    // "stop"   -> stop the game on all nodes
constexpr int  BTN_STATUS_PIN = 0;     // "status" -> request score/time

// ---------------------------------------------------------------------------
//  WiFi provisioning — hold this button PROVISION_HOLD_MS to wipe the saved
//  WiFi credentials and reboot into the "funtoo_setup" config hotspot.
//  GPIO35 is INPUT-ONLY (no internal pull-up) -> needs an external pull-up.
// ---------------------------------------------------------------------------
constexpr int      PROVISION_BTN_PIN = 35;
constexpr uint32_t PROVISION_HOLD_MS = 5000;

//  WiFi reconnect policy. Each attempt is given WIFI_RETRY_MS to associate;
//  after WIFI_MAX_RETRIES failed attempts the master falls back to the setup
//  portal so the operator can fix the credentials (the saved ones are kept).
constexpr int WIFI_MAX_RETRIES = 10;

constexpr const char* SETUP_AP_SSID = "funtoo_setup";
constexpr const char* SETUP_AP_PASS = "12345678";

//  Firmware version reported to the cloud and checked against OTA pushes
//  (an OTA whose "version" equals this is treated as already up to date).
constexpr const char* FIRMWARE_VERSION = "1.0.0";

constexpr long DEBUG_BAUD      = 115200;

}  // namespace Config
