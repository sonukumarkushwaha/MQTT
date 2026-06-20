#pragma once
// ============================================================================
//  Protocol  (SLAVE)  -  JSON command layer.
//
//  Receives the master's commands and dispatches them; builds JSON replies
//  that ALWAYS carry this node's id, plus an "ack" for start/stop and a full
//  status payload (score / time / pins) for status requests.
//
//  Replies the slave can send:
//      ok      -> {"cmd":"ok","from":1}                       (answer to "hi")
//      started -> {"cmd":"started","from":1,"timer":30}       (answer to "start")
//      status  -> {"cmd":"status","node":1,"timer":42,"score":7,"pin":2}
// ============================================================================

#include <Arduino.h>
#include <ArduinoJson.h>
#include "Rs485Transport.h"
#include "GameNode.h"

class Protocol {
public:
    // Fired when a command addressed to THIS node arrives.
    // `cmd` is "start" / "stop" / "status" / ...; doc holds the full message.
    using CommandHandler = void (*)(const char* cmd, const JsonDocument& doc);

    Protocol(Rs485Transport& transport, GameNode& node);

    void begin();
    void onCommand(CommandHandler handler) { _handler = handler; }

    // --- Outgoing replies --------------------------------------------------
    void sendOk();                           // {"cmd":"ok","from":<id>}
    void sendStarted(uint16_t timer);        // {"cmd":"started","from":<id>,"timer":t}
    void sendStopped();                      // {"cmd":"stopped","from":<id>}  (ack for stop)
    void sendHolding();                      // {"cmd":"holding","from":<id>}  (ack for hold)
    void sendStatus();                       // {"cmd":"status","node":<id>,"timer":..,"score":..}
    void send(const JsonDocument& doc);      // generic escape hatch

    // --- Pump --------------------------------------------------------------
    // Call every loop(): reads a line, ignores commands for other nodes,
    // parses + dispatches commands meant for this node.
    void poll();

private:
    Rs485Transport& _transport;
    GameNode&       _node;
    CommandHandler  _handler = nullptr;
};
