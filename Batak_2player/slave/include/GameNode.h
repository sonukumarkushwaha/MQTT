#pragma once
// ============================================================================
//  GameNode  -  Reactometer game engine for ONE slave node.
//
//  Fully NON-BLOCKING: every call to update() returns immediately, so the
//  RS485 layer in the main loop is never starved. No while/delay loops.
//
//  Hardware (see Config.h): 4x PCF8574 over I2C — two drive the lights
//  (active-LOW), two read the buttons (press = LOW) — plus a buzzer.
//
//  States:
//    IDLE      - attract animation runs; waiting for a "start" over RS485.
//    RUNNING   - a game is in progress in mode 1, 2 or 3.
//    GAMEOVER  - brief blink, then back to IDLE.
//
//  Modes:
//    1  - one random light at a time; hit it before the (shrinking) window
//         closes to score. Misses just move on.
//    2  - several lights lit at once; press each to clear it, a new one
//         replaces it. Score per clear.
//    3  - like mode 1, but a wrong press OR a miss costs a point (min 0).
// ============================================================================

#include <Arduino.h>
#include <PCF8574.h>
#include "Config.h"

class GameNode {
public:
    void begin();

    void start(uint16_t timerSeconds, uint8_t mode);  // from RS485 "start"
    void hold(uint16_t timerSeconds);                 // from RS485 "hold" -> lights off, wait
    void stop();                                       // from RS485 "stop" -> game over
    void update();                                     // call every loop()

    void setBaseSpeed(uint32_t ms);                   // from RS485 "config" (base_speed)

    // --- Accessors used to build a status reply --------------------------
    bool     isRunning()     const { return _state == RUNNING; }
    uint16_t timeRemaining() const { return _timer; }
    uint32_t score()         const { return _score; }
    int      lastPin()       const { return _lastPin; }   // last button pressed (-1 = none)
    uint8_t  mode()          const { return _mode; }

    // Diagnostics: index of the lowest currently-pressed button, or -1 if none.
    // Lets the bench test verify input wiring without running a game.
    int      pressedPin();

private:
    enum State { IDLE, RUNNING, HOLD, GAMEOVER };

    // --- Light / button helpers (index 0..NUM_LIGHTS-1) ------------------
    void lightOn(int i);
    void lightOff(int i);
    void allLightsOff();
    void allLightsOn();
    bool pressed(int i);                 // true while the button under light i is held
    bool i2cPresent(uint8_t addr);       // does a chip ACK at this address?

    // --- State machine ---------------------------------------------------
    void enterIdle();
    void updateIdle();
    void updateRunning();
    void updateHold();
    void updateGameOver();
    void tickTimer();

    // --- Mode helpers ----------------------------------------------------
    void     updateMode1or3();           // mode 1 and 3 share the engine
    void     updateMode2();
    void     refillMode2();              // keep MODE2_ACTIVE lights lit
    void     pickNextLight();            // mode 1/3: light a fresh random target
    int      lightsInPlay() const;       // PHASE1_LIGHTS first half, else NUM_LIGHTS
    uint32_t currentSpeed() const;       // shrinking reaction window

    // --- Buzzer ----------------------------------------------------------
    void beep();
    void updateBuzzer();

    PCF8574 _out1{Config::PCF_OUT1_ADDR};
    PCF8574 _out2{Config::PCF_OUT2_ADDR};
    PCF8574 _in1 {Config::PCF_IN1_ADDR};
    PCF8574 _in2 {Config::PCF_IN2_ADDR};

    // Set true at boot only if the chip ACKs. I/O to an absent chip is skipped
    // so a missing/miswired PCF can't block the loop on I2C timeouts.
    bool _out1ok = false, _out2ok = false, _in1ok = false, _in2ok = false;

    State    _state      = IDLE;
    uint8_t  _mode       = 1;
    uint32_t _baseSpeed  = Config::SPEED_BASE_MS;   // runtime, set via "config"
    uint16_t _timer      = 0;            // seconds remaining
    uint16_t _timerTotal = 0;
    uint32_t _score      = 0;
    int      _lastPin    = -1;

    uint32_t _lastTickMs   = 0;          // 1-second countdown
    uint32_t _lastSampleMs = 0;          // throttle button reads during a game
    uint32_t _lightOnMs    = 0;          // when the current target lit (mode 1/3)
    int      _curLight   = -1;           // current target (mode 1/3)
    int      _prevLight  = -1;           // for non-repeating randoms
    bool     _scoredThis = false;        // already scored the current target?

    int      _active[Config::NUM_LIGHTS];  // mode 2 active set (-1 = empty slot)
    int      _activeCount = 0;

    uint32_t _buzzerOffMs = 0;

    uint32_t _animMs   = 0;              // idle / game-over animation timing
    int      _animStep = 0;
};
