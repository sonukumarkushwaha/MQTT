#pragma once
// ============================================================================
//  Rs485Transport  -  Low-level half-duplex RS485 line driver.
//
//  Responsibilities (and ONLY these):
//    * Own the UART and the DE/RE direction pin.
//    * Stay in RECEIVE mode by default ("always listening").
//    * Send a raw line of text, flipping direction safely around the write.
//    * Hand back one complete '\n'-terminated line when one has arrived.
//
//  It knows NOTHING about JSON or game commands. That lives one layer up
//  (Protocol), so you can change the wire format later without touching this.
// ============================================================================

#include <Arduino.h>
#include <SoftwareSerial.h>
#include "Config.h"

class Rs485Transport {
public:
    Rs485Transport();

    // Configure UART + direction pin. Call once from setup().
    void begin();

    // Transmit one line. The terminator is appended automatically.
    // Handles DE/RE: switch to TX, write, wait for bytes to leave, switch back.
    void sendLine(const String& line);

    // Non-blocking receive. Call every loop().
    // Returns true and fills `out` when a full line has been received.
    // Returns false otherwise (still accumulating, or nothing waiting).
    bool readLine(String& out);

private:
    void enableTransmit();   // DE/RE HIGH
    void enableReceive();    // DE/RE LOW  (idle / listening state)

    SoftwareSerial _uart;
    String         _rxBuffer;   // accumulates the in-progress line
};
