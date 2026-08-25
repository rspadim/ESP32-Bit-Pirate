// Zigbee <-> UART bridge co-processor firmware (env c6-zigbee-uart-bridge)
//
// Runs on a dedicated ESP32-C6/H2 board next to the host tool. Thin serial
// shell over ZigbeeBridgeCore, which holds all protocol logic:
//   Host   -> one command per line (\n terminated)
//   Bridge -> payload lines closed by "ok" / "fail [reason]"
//             plus unsolicited "event <text>" pushes
//
// Wiring (flat cable, same pin numbers cross over TX/RX):
//   Host RX pin 1 <-> Bridge TX pin 1
//   Host TX pin 2 <-> Bridge RX pin 2

#include <Arduino.h>

#include <string>

#include "Bridge/ZigbeeBridgeCore.h"
#include "Services/ZigbeeService.h"

namespace {

constexpr uint32_t kBridgeBaud = 115200;
constexpr int kBridgeRxPin = 2; // host TX lands here
constexpr int kBridgeTxPin = 1; // goes to host RX
constexpr size_t kMaxLineLength = 128;

ZigbeeService zigbeeService;
ZigbeeBridgeCore core(zigbeeService);

std::string pendingLine;

void flushOutput() {
    for (const auto& line : core.output()) {
        Serial1.print(line.c_str());
        Serial1.print('\n');
    }
    core.clearOutput();
}

}  // namespace

void setup() {
    Serial.begin(115200); // USB console for debugging
    Serial1.begin(kBridgeBaud, SERIAL_8N1, kBridgeRxPin, kBridgeTxPin);
    core.pumpEvents();    // emits the ready banner as an event line
    flushOutput();
}

void loop() {
    while (Serial1.available() > 0) {
        const char c = static_cast<char>(Serial1.read());
        if (c == '\n') {
            if (!pendingLine.empty()) {
                core.handleLine(pendingLine);
                pendingLine.clear();
                flushOutput();
            }
            continue;
        }
        if (c != '\r' && pendingLine.size() < kMaxLineLength) {
            pendingLine.push_back(c);
        }
    }
    // Push asynchronous events even when no command is running
    core.pumpEvents();
    flushOutput();
}
