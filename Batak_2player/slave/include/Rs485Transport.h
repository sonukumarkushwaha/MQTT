#pragma once
// ============================================================================
//  Rs485Transport  -  Low-level half-duplex RS485 line driver.
//  (Identical on master and slave — it only moves '\n'-terminated lines and
//   knows nothing about JSON or commands.)
//
//  Default state is RECEIVE, so the slave is "always listening". It only
//  flips to transmit briefly to send a reply, then returns to listening.
// ============================================================================

#include <Arduino.h>
#include <SoftwareSerial.h>
#include "Config.h"

class Rs485Transport {
public:
    Rs485Transport();

    void begin();                       // configure UART + DE/RE; idle in RX
    void sendLine(const String& line);  // TX one line (terminator auto-added)
    bool readLine(String& out);         // non-blocking; true when a full line is ready

private:
    void enableTransmit();   // DE/RE HIGH
    void enableReceive();    // DE/RE LOW (idle / listening)

    SoftwareSerial _uart;
    String         _rxBuffer;
};
