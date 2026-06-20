#include "Rs485Transport.h"

Rs485Transport::Rs485Transport()
    : _uart(Config::RS485_RX_PIN, Config::RS485_TX_PIN) {   // SoftwareSerial(rx, tx)
    _rxBuffer.reserve(Config::RX_BUFFER_SIZE);
}

void Rs485Transport::begin() {
    pinMode(Config::RS485_DE_RE_PIN, OUTPUT);
    enableReceive();   // default: listening

    _uart.begin(Config::RS485_BAUD);
}

void Rs485Transport::enableTransmit() {
    digitalWrite(Config::RS485_DE_RE_PIN, HIGH);
    delay(2);   // let the transceiver settle before driving (matches working sketch)
}

void Rs485Transport::enableReceive() {
    digitalWrite(Config::RS485_DE_RE_PIN, LOW);
}

void Rs485Transport::sendLine(const String& line) {
    enableTransmit();

    // Preamble: throwaway bytes that absorb the RS485 turnaround glitch so the
    // first real character ('{') of the JSON survives. The receiver re-syncs on
    // '{' and discards everything before it, so these bytes' values don't matter.
    for (int i = 0; i < 8; ++i) _uart.write((uint8_t)0x00);

    _uart.print(line);
    _uart.print(Config::MSG_TERMINATOR);
    _uart.flush();   // BLOCKS until every byte has physically left the UART.
    delay(2);        // hold TX a moment longer so the last bits clear the wire
                     // before flipping back to RX (matches working sketch).

    enableReceive();
}

bool Rs485Transport::readLine(String& out) {
    while (_uart.available()) {
        char c = (char)_uart.read();

        if (c == Config::MSG_TERMINATOR) {
            if (_rxBuffer.length() == 0) {
                continue;            // ignore empty lines / stray \r\n
            }
            out = _rxBuffer;
            _rxBuffer = "";
            return true;             // one complete line delivered
        }

        if (c == '\r') {
            continue;                // tolerate CR before LF
        }

        // Frame-sync: ignore any leading noise (RS485 turnaround glitch /
        // preamble bytes) until the JSON object actually begins with '{'.
        if (_rxBuffer.length() == 0 && c != '{') {
            continue;
        }

        // Guard against a runaway / corrupted stream filling RAM.
        if (_rxBuffer.length() < Config::RX_BUFFER_SIZE) {
            _rxBuffer += c;
        } else {
            _rxBuffer = "";          // drop the malformed frame, resync
        }
    }
    return false;
}
