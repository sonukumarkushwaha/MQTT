#include "Protocol.h"

Protocol::Protocol(Rs485Transport& transport)
    : _transport(transport) {}

void Protocol::begin() {
    _transport.begin();
}

// ---------------------------------------------------------------------------
//  Outgoing commands
// ---------------------------------------------------------------------------
void Protocol::sendHello(uint8_t node) {
    JsonDocument doc;
    doc["cmd"]  = "hi";                 // connection check
    doc["from"] = Config::MASTER_ID;    // master is always id 0
    doc["node"] = node;
    send(doc);
}

void Protocol::sendStart(uint8_t node, uint16_t timerSeconds, uint8_t mode) {
    JsonDocument doc;
    doc["cmd"]   = "start";
    doc["from"]  = Config::MASTER_ID;
    doc["node"]  = node;
    doc["timer"] = timerSeconds;
    doc["mode"]  = mode;
    send(doc);
}

void Protocol::sendHold(uint8_t node, uint16_t timerSeconds) {
    JsonDocument doc;
    doc["cmd"]   = "hold";
    doc["from"]  = Config::MASTER_ID;
    doc["node"]  = node;
    doc["timer"] = timerSeconds;
    send(doc);
}

void Protocol::sendStop(uint8_t node) {
    JsonDocument doc;
    doc["cmd"]  = "stop";
    doc["from"] = Config::MASTER_ID;
    doc["node"] = node;
    send(doc);
}

void Protocol::sendConfig(uint8_t node, long baseSpeed) {
    JsonDocument doc;
    doc["cmd"]  = "config";
    doc["from"] = Config::MASTER_ID;
    doc["node"] = node;
    doc["base"] = baseSpeed;        // new SPEED_BASE_MS for the slave
    send(doc);
}

void Protocol::sendStatus(uint8_t node) {
    JsonDocument doc;
    doc["cmd"]  = "status";
    doc["from"] = Config::MASTER_ID;
    doc["node"] = node;
    send(doc);
}

void Protocol::send(const JsonDocument& doc) {
    String line;
    serializeJson(doc, line);
    _transport.sendLine(line);

    Serial.print(F("[TX] "));
    Serial.println(line);
}

// ---------------------------------------------------------------------------
//  Incoming pump
// ---------------------------------------------------------------------------
void Protocol::poll() {
    String line;
    if (!_transport.readLine(line)) {
        return;
    }

    Serial.print(F("[RX] "));
    Serial.println(line);

    JsonDocument doc;
    DeserializationError err = deserializeJson(doc, line);
    if (err) {
        Serial.print(F("[RX] JSON parse error: "));
        Serial.println(err.c_str());
        return;
    }

    if (_handler) {
        _handler(doc);
    }
}
