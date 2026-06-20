#pragma once
// ============================================================================
//  Config.h  (SLAVE)  -  All hardware / protocol settings in one place.
//
//  Must MATCH the master's RS485 baud + framing exactly. Only this slave's
//  identity (NODE_ID) and its game pins differ between boards.
// ============================================================================

#include <Arduino.h>

// ---------------------------------------------------------------------------
//  Identity
// ---------------------------------------------------------------------------
//  NODE_ID is normally injected from platformio.ini (-D NODE_ID=...).
//  This default is only used if that flag is missing.
#ifndef NODE_ID
#define NODE_ID 2
#endif

namespace Config {

constexpr uint8_t kNodeId = NODE_ID;

// ---------------------------------------------------------------------------
//  RS485 transceiver wiring  (identical scheme to the master)
// ---------------------------------------------------------------------------
constexpr int  RS485_DE_RE_PIN = 25;   // LOW = receive (idle), HIGH = transmit
constexpr int  RS485_RX_PIN    = 16;   // RO -> ESP32 RX
constexpr int  RS485_TX_PIN    = 17;   // DI -> ESP32 TX
constexpr int  RS485_UART_NUM  = 2;    // (unused with SoftwareSerial; kept for reference)
constexpr long RS485_BAUD      = 9600; // MUST equal master

constexpr char   MSG_TERMINATOR  = '\n';
constexpr size_t RX_BUFFER_SIZE  = 256;

// ---------------------------------------------------------------------------
//  Reactometer hardware — 4x PCF8574 over I2C + a buzzer
// ---------------------------------------------------------------------------
//  Two PCF8574s drive the lights (via MOSFET drivers, ACTIVE-LOW: writing LOW
//  turns a light ON, HIGH turns it OFF). Two more read the buttons under each
//  light (a press reads LOW). Light index i maps to:
//     i < 8  -> OUT1 pin i      (button on IN1 pin i)
//     i >= 8 -> OUT2 pin (i-8)  (button on IN2 pin (i-8))
constexpr int     I2C_SDA       = 21;
constexpr int     I2C_SCL       = 22;
constexpr uint8_t PCF_OUT1_ADDR = 0x3A;   // lights 0..7
constexpr uint8_t PCF_OUT2_ADDR = 0x3C;   // lights 8..15
constexpr uint8_t PCF_IN1_ADDR  = 0x38;   // buttons 0..7
constexpr uint8_t PCF_IN2_ADDR  = 0x39;   // buttons 8..15

//  PCF8574 is a STANDARD-MODE part — its max I2C clock is 100 kHz. Running the
//  bus faster (e.g. 400 kHz) makes reads unreliable and they often come back
//  stuck LOW, which looks like a button is "always pressed".
constexpr uint32_t PCF_I2C_HZ = 100000;

//  The PCF is slow to drive the bus after addressing; wait this long before
//  sampling an input so the read is stable. (microseconds — raise if flaky.)
constexpr uint32_t PCF_READ_DELAY_US = 1000;

//  How often the running game samples the buttons (milliseconds). The PCF is
//  slow, so we DON'T read it every loop — we read at this fixed rate. Raise it
//  to read slower, lower it for snappier response. (Idle test uses ~120 ms.)
constexpr uint32_t INPUT_SAMPLE_MS = 60;

//  How many lights/buttons are actually wired (max 16). Change this to scale
//  the playfield up or down without touching any logic.
constexpr int NUM_LIGHTS = 12;

//  Button polarity. true  -> pressed reads LOW  (button to GND, idle HIGH) <- default
//                   false -> pressed reads HIGH (button to 3.3V, idle LOW)
//  If the score counts up non-stop right after start, your buttons are the
//  opposite of this setting — flip it.
constexpr bool INPUT_ACTIVE_LOW = true;

//  During the FIRST half of a game (modes 1 & 3) only these front lights play;
//  the full NUM_LIGHTS open up in the second half.
constexpr int PHASE1_LIGHTS = 6;

//  Buzzer: short beep on a correct hit.
constexpr int      BUZZER_PIN = 26;
constexpr uint32_t BEEP_MS    = 80;

//  Local STOP button — ends the current game on this board directly (in
//  addition to a "stop" command over RS485). Active-LOW.
//  NOTE: GPIO 34 is INPUT-ONLY with NO internal pull-up — add an external
//  ~10k pull-up to 3.3V, same as the master's stop button.
constexpr int BTN_STOP_PIN = 34;

// ---------------------------------------------------------------------------
//  Mode 1 / 3 — reaction window per light (how long a light stays lit waiting
//  for the press). Starts at SPEED_BASE_MS and shrinks by SPEED_STEP_MS every
//  SPEED_STEP_EVERY_S seconds of play, down to SPEED_MIN_MS (gets harder).
// ---------------------------------------------------------------------------
constexpr uint32_t SPEED_BASE_MS      = 300;
constexpr uint32_t SPEED_STEP_MS      = 50;
constexpr uint32_t SPEED_STEP_EVERY_S = 10;
constexpr uint32_t SPEED_MIN_MS       = 100;

// ---------------------------------------------------------------------------
//  Mode 2 — how many lights glow simultaneously (press each to clear it).
// ---------------------------------------------------------------------------
constexpr int MODE2_ACTIVE = 5;

//  Idle attract-animation step interval (a single light chases around).
constexpr uint32_t ANIM_STEP_MS = 120;

//  Autonomous status push: when a score changes the slave reports it without
//  being polled. Each node waits (id * this) ms first so two players' pushes
//  don't collide on the half-duplex bus.
constexpr uint32_t PUSH_STAGGER_MS = 80;

// ---------------------------------------------------------------------------
//  Diagnostics
// ---------------------------------------------------------------------------
constexpr long DEBUG_BAUD = 115200;

}  // namespace Config
