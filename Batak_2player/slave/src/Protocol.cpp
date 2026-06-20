#include "Protocol.h"

Protocol::Protocol(Rs485Transport& transport, GameNode& node)
    : _transport(transport), _node(node) {}

void Protocol::begin() {
    _transport.begin();
}

// ---------------------------------------------------------------------------
//  Outgoing replies — every reply carries this node's id.
// ---------------------------------------------------------------------------
void Protocol::sendOk() {
    JsonDocument doc;
    doc["cmd"]  = "ok";
    doc["from"] = Config::kNodeId;   // "I am here, I am node <id>"
    send(doc);
}

void Protocol::sendStarted(uint16_t timer) {
    JsonDocument doc;
    doc["cmd"]   = "started";
    doc["from"]  = Config::kNodeId;
    doc["timer"] = timer;            // echo the timer we actually started with
    send(doc);
}

void Protocol::sendStopped() {
    JsonDocument doc;
    doc["cmd"]  = "stopped";
    doc["from"] = Config::kNodeId;   // confirm to the master we ended the game
    send(doc);
}

void Protocol::sendHolding() {
    JsonDocument doc;
    doc["cmd"]  = "holding";
    doc["from"] = Config::kNodeId;   // confirm we went dark / are holding
    send(doc);
}

void Protocol::sendStatus() {
    JsonDocument doc;
    doc["cmd"]   = "status";
    doc["node"]  = Config::kNodeId;
    doc["timer"] = _node.timeRemaining();
    doc["score"] = _node.score();
    doc["pin"]   = _node.lastPin();      // last button pressed (-1 = none yet)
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

    // Print EVERY line seen on the bus, so the monitor shows all traffic.
    Serial.print(F("[RX] "));
    Serial.println(line);

    JsonDocument doc;
    DeserializationError err = deserializeJson(doc, line);
    if (err) {
        Serial.print(F("[RX] parse error: "));
        Serial.println(err.c_str());
        return;
    }

    // Only ACT on commands addressed to THIS node (others are just logged).
    int targetNode = doc["node"] | -1;
    if (targetNode != Config::kNodeId) {
        Serial.printf("     (ignored: for node %d, I am %u)\n",
                      targetNode, Config::kNodeId);
        return;
    }

    const char* cmd = doc["cmd"] | "";
    if (_handler) {
        _handler(cmd, doc);
    }
}
