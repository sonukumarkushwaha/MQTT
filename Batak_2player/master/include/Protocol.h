#pragma once
// ============================================================================
//  Protocol  -  JSON command layer for the MASTER.
//
//  Builds and sends the game commands:
//      start   ->  {"cmd":"start","node":1,"timer":60}
//      stop    ->  {"cmd":"stop","node":1}
//      status  ->  {"cmd":"status","node":1}
//
//  ...and parses whatever JSON the slaves send back, handing it to a
//  user-supplied callback. To add a new command later, just add one more
//  send* method (or use the generic send()). The transport layer underneath
//  never changes.
// ============================================================================

#include <Arduino.h>
#include <ArduinoJson.h>
#include "Rs485Transport.h"

class Protocol {
public:
    // Callback signature for messages received from a slave.
    // `doc` is the parsed JSON; valid only for the duration of the call.
    using MessageHandler = void (*)(const JsonDocument& doc);

    explicit Protocol(Rs485Transport& transport);

    void begin();

    // Register the function that handles incoming slave messages.
    void onMessage(MessageHandler handler) { _handler = handler; }

    // --- Outgoing commands (all carry "from": MASTER_ID) -------------------
    void sendHello(uint8_t node);                                    // {"cmd":"hi", ...}
    void sendStart(uint8_t node, uint16_t timerSeconds, uint8_t mode); // {"cmd":"start", ...,"timer":t,"mode":m}
    void sendHold(uint8_t node, uint16_t timerSeconds);              // {"cmd":"hold", ...,"timer":t}
    void sendStop(uint8_t node);                                     // {"cmd":"stop", ...}
    void sendStatus(uint8_t node);                                   // {"cmd":"status", ...}
    void sendConfig(uint8_t node, long baseSpeed);                   // {"cmd":"config", ...,"base":b}

    // Generic escape hatch: build any document yourself and ship it.
    void send(const JsonDocument& doc);

    // --- Pump --------------------------------------------------------------
    // Call every loop(): drains the transport, parses lines, fires callback.
    void poll();

private:
    Rs485Transport& _transport;
    MessageHandler  _handler = nullptr;
};
