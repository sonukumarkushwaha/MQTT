#include "GameNode.h"
#include <Wire.h>

// ---------------------------------------------------------------------------
//  Setup
// ---------------------------------------------------------------------------
void GameNode::begin() {
    Wire.begin(Config::I2C_SDA, Config::I2C_SCL);

    // Probe each chip once (raw I2C ping). We only do I/O to chips that answer,
    // so a missing/miswired PCF can't block the loop with I2C read timeouts.
    _out1ok = i2cPresent(Config::PCF_OUT1_ADDR);
    _out2ok = i2cPresent(Config::PCF_OUT2_ADDR);
    _in1ok  = i2cPresent(Config::PCF_IN1_ADDR);
    _in2ok  = i2cPresent(Config::PCF_IN2_ADDR);
    Serial.printf("PCF8574 scan: OUT1(0x%02X)=%s  OUT2(0x%02X)=%s  "
                  "IN1(0x%02X)=%s  IN2(0x%02X)=%s\n",
                  Config::PCF_OUT1_ADDR, _out1ok ? "OK" : "--",
                  Config::PCF_OUT2_ADDR, _out2ok ? "OK" : "--",
                  Config::PCF_IN1_ADDR,  _in1ok  ? "OK" : "--",
                  Config::PCF_IN2_ADDR,  _in2ok  ? "OK" : "--");
    if (!_out1ok || !_out2ok || !_in1ok || !_in2ok) {
        Serial.println(F("** WARNING: a PCF8574 did not respond. Check power, "
                         "wiring, I2C pull-ups (4.7k on SDA/SCL) and addresses. **"));
    }

    // IMPORTANT: this PCF8574 library wants begin() called BEFORE pinMode(),
    // exactly like the known-good test sketch. The reverse order left the
    // inputs unreadable (every read came back the same / no presses seen).
    _out1.begin();
    _out2.begin();
    _in1.begin();
    _in2.begin();

    for (int i = 0; i < 8; ++i) {
        _out1.pinMode(i, OUTPUT);
        _out2.pinMode(i, OUTPUT);
        _in1.pinMode(i, INPUT);
        _in2.pinMode(i, INPUT);
    }

    Wire.setClock(Config::PCF_I2C_HZ);   // 100 kHz — PCF8574 max (set after begins)
    Wire.setTimeOut(10);                 // ms: don't stall the loop on a glitch

    pinMode(Config::BUZZER_PIN, OUTPUT);
    digitalWrite(Config::BUZZER_PIN, LOW);

    allLightsOff();
    enterIdle();
}

// ---------------------------------------------------------------------------
//  Light / button helpers.  Lights are ACTIVE-LOW (LOW = on, HIGH = off).
// ---------------------------------------------------------------------------
int GameNode::pressedPin() {
    for (int i = 0; i < Config::NUM_LIGHTS; ++i)
        if (pressed(i)) return i;
    return -1;
}

bool GameNode::i2cPresent(uint8_t addr) {
    Wire.beginTransmission(addr);
    return Wire.endTransmission() == 0;   // 0 = device ACKed
}

void GameNode::lightOn(int i) {
    if (i < 8) { if (_out1ok) _out1.digitalWrite(i, LOW); }
    else       { if (_out2ok) _out2.digitalWrite(i - 8, LOW); }
}

void GameNode::lightOff(int i) {
    if (i < 8) { if (_out1ok) _out1.digitalWrite(i, HIGH); }
    else       { if (_out2ok) _out2.digitalWrite(i - 8, HIGH); }
}

void GameNode::allLightsOff() {
    for (int i = 0; i < 8; ++i) {
        if (_out1ok) _out1.digitalWrite(i, HIGH);
        if (_out2ok) _out2.digitalWrite(i, HIGH);
    }
}

void GameNode::allLightsOn() {
    for (int i = 0; i < 8; ++i) {
        if (_out1ok) _out1.digitalWrite(i, LOW);
        if (_out2ok) _out2.digitalWrite(i, LOW);
    }
}

bool GameNode::pressed(int i) {
    int raw;
    if (i < 8) {
        if (!_in1ok) return false;
        delayMicroseconds(Config::PCF_READ_DELAY_US);   // let the slow PCF settle
        raw = _in1.digitalRead(i);
    } else {
        if (!_in2ok) return false;
        delayMicroseconds(Config::PCF_READ_DELAY_US);
        raw = _in2.digitalRead(i - 8);
    }
    return Config::INPUT_ACTIVE_LOW ? (raw == LOW) : (raw == HIGH);
}

// ---------------------------------------------------------------------------
//  Public control (driven by RS485 commands)
// ---------------------------------------------------------------------------
void GameNode::start(uint16_t timerSeconds, uint8_t mode) {
    _mode       = (mode == 0) ? 1 : mode;
    _timer      = timerSeconds;
    _timerTotal = timerSeconds;
    _score        = 0;
    _lastPin      = -1;
    _prevLight    = -1;
    _curLight     = -1;
    _lastTickMs   = millis();
    _lastSampleMs = millis();

    allLightsOff();

    if (_mode == 2) {
        _activeCount = 0;
        refillMode2();          // light the initial simultaneous set
    } else {
        pickNextLight();        // mode 1 / 3: first target
    }

    _state = RUNNING;
}

void GameNode::hold(uint16_t timerSeconds) {
    // Another node is playing — go dark and wait out the timer (or a stop).
    _timer      = timerSeconds;
    _timerTotal = timerSeconds;
    _lastTickMs = millis();
    allLightsOff();
    _state = HOLD;
}

void GameNode::stop() {
    _state    = GAMEOVER;
    _timer    = 0;
    _animStep = 0;
    _animMs   = millis();
    allLightsOff();
}

void GameNode::setBaseSpeed(uint32_t ms) {
    if (ms > 0) _baseSpeed = ms;
}

// ---------------------------------------------------------------------------
//  Main pump
// ---------------------------------------------------------------------------
void GameNode::update() {
    updateBuzzer();
    switch (_state) {
        case IDLE:     updateIdle();     break;
        case RUNNING:  updateRunning();  break;
        case HOLD:     updateHold();     break;
        case GAMEOVER: updateGameOver(); break;
    }
}

void GameNode::enterIdle() {
    _state    = IDLE;
    _animStep = 0;
    _animMs   = millis();
    allLightsOff();
}

// Attract mode: a single light chases around the playfield.
void GameNode::updateIdle() {
    if (millis() - _animMs < Config::ANIM_STEP_MS) return;
    _animMs = millis();

    allLightsOff();
    lightOn(_animStep % Config::NUM_LIGHTS);
    _animStep++;
}

void GameNode::tickTimer() {
    uint32_t now = millis();
    if (now - _lastTickMs >= 1000) {
        _lastTickMs += 1000;
        if (_timer > 0) _timer--;
    }
}

void GameNode::updateRunning() {
    tickTimer();
    if (_timer == 0) { stop(); return; }   // time up -> game over

    if (_mode == 2) updateMode2();
    else            updateMode1or3();
}

// ---------------------------------------------------------------------------
//  HOLD — lights stay off while another node plays; just run the timer down.
//  Ends (back to idle) when the timer expires; a "stop" command ends it early.
// ---------------------------------------------------------------------------
void GameNode::updateHold() {
    tickTimer();
    if (_timer == 0) { enterIdle(); return; }
    // lights remain off (set on entry); nothing else to do.
}

// ---------------------------------------------------------------------------
//  Mode 1 (and Mode 3 = mode 1 with penalties)
// ---------------------------------------------------------------------------
int GameNode::lightsInPlay() const {
    // First half of the game uses only the front lights.
    return (_timer > _timerTotal / 2) ? Config::PHASE1_LIGHTS : Config::NUM_LIGHTS;
}

uint32_t GameNode::currentSpeed() const {
    if (_baseSpeed <= Config::SPEED_MIN_MS) return Config::SPEED_MIN_MS;
    uint32_t elapsed = _timerTotal - _timer;                 // seconds played
    uint32_t steps   = elapsed / Config::SPEED_STEP_EVERY_S;
    uint32_t reduce  = steps * Config::SPEED_STEP_MS;
    if (reduce >= _baseSpeed - Config::SPEED_MIN_MS)
        return Config::SPEED_MIN_MS;
    return _baseSpeed - reduce;                              // runtime base (MQTT)
}

void GameNode::pickNextLight() {
    if (_curLight >= 0) lightOff(_curLight);

    int count = lightsInPlay();
    int n;
    if (count <= 1) {
        n = 0;
    } else {
        do { n = random(0, count); } while (n == _prevLight);
    }
    _prevLight  = n;
    _curLight   = n;
    _scoredThis = false;
    _lightOnMs  = millis();
    lightOn(_curLight);
}

void GameNode::updateMode1or3() {
    const bool penalty = (_mode == 3);

    // Sample the buttons at a fixed (slow) rate — the PCF is slow, so we must
    // not read it every loop. The light-window timing below is independent.
    if (millis() - _lastSampleMs >= Config::INPUT_SAMPLE_MS) {
        _lastSampleMs = millis();

        // 1) Correct hit on the lit target.
        if (!_scoredThis && pressed(_curLight)) {
            _score++;
            _lastPin    = _curLight;
            _scoredThis = true;
            beep();
            pickNextLight();
            return;
        }

        // 2) Mode 3 only: a press on any OTHER light is a wrong press -> penalty.
        if (penalty) {
            int count = lightsInPlay();
            for (int i = 0; i < count; ++i) {
                if (i == _curLight) continue;
                if (pressed(i)) {
                    if (_score > 0) _score--;
                    _lastPin = i;
                    pickNextLight();
                    return;
                }
            }
        }
    }

    // 3) Window closed without a correct hit -> miss (penalty in mode 3).
    if (millis() - _lightOnMs >= currentSpeed()) {
        if (penalty && _score > 0) _score--;
        pickNextLight();
    }
}

// ---------------------------------------------------------------------------
//  Mode 2 — several lights at once, clear each by pressing it.
// ---------------------------------------------------------------------------
void GameNode::refillMode2() {
    int target = Config::MODE2_ACTIVE;
    if (target > Config::NUM_LIGHTS) target = Config::NUM_LIGHTS;

    // Grow the slot array to `target`, marking new slots empty.
    if (_activeCount < target) {
        for (int s = _activeCount; s < target; ++s) _active[s] = -1;
        _activeCount = target;
    }

    // Fill every empty slot with a fresh light not already active.
    for (int s = 0; s < _activeCount; ++s) {
        if (_active[s] >= 0) continue;

        int li, guard = 0;
        bool dup;
        do {
            li  = random(0, Config::NUM_LIGHTS);
            dup = false;
            for (int t = 0; t < _activeCount; ++t)
                if (_active[t] == li) { dup = true; break; }
        } while (dup && ++guard < 50);

        _active[s] = li;
        lightOn(li);
    }
}

void GameNode::updateMode2() {
    // Sample the buttons at the fixed slow rate (don't hammer the PCF).
    if (millis() - _lastSampleMs >= Config::INPUT_SAMPLE_MS) {
        _lastSampleMs = millis();
        for (int s = 0; s < _activeCount; ++s) {
            int li = _active[s];
            if (li < 0) continue;
            if (pressed(li)) {
                _score++;
                _lastPin   = li;
                lightOff(li);
                _active[s] = -1;     // slot freed; refill below
                beep();
            }
        }
    }
    refillMode2();
}

// ---------------------------------------------------------------------------
//  Game over — blink everything a few times, then return to idle.
// ---------------------------------------------------------------------------
void GameNode::updateGameOver() {
    if (millis() - _animMs < 300) return;
    _animMs = millis();

    if (_animStep >= 8) { enterIdle(); return; }
    if (_animStep % 2 == 0) allLightsOn();
    else                    allLightsOff();
    _animStep++;
}

// ---------------------------------------------------------------------------
//  Buzzer — non-blocking pulse.
// ---------------------------------------------------------------------------
void GameNode::beep() {
    digitalWrite(Config::BUZZER_PIN, HIGH);
    _buzzerOffMs = millis() + Config::BEEP_MS;
}

void GameNode::updateBuzzer() {
    if (_buzzerOffMs && millis() >= _buzzerOffMs) {
        digitalWrite(Config::BUZZER_PIN, LOW);
        _buzzerOffMs = 0;
    }
}
