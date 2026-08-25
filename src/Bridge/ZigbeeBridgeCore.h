#pragma once

#include <string>
#include <vector>

#include "Interfaces/IZigbeeService.h"

// Protocol server for the Zigbee UART bridge (see c6-zigbee-uart-bridge).
//
// Transport-agnostic so it can be unit tested without hardware: callers feed
// complete command lines and read back response lines from the output buffer,
// one line per entry. Wire contract (mirrored by SerialZigbeeService):
//   payload lines..., closed by "ok" | "fail [reason]"
//   "event <text>" lines are pushed asynchronously
class ZigbeeBridgeCore {
public:
    explicit ZigbeeBridgeCore(IZigbeeService& service);

    // Handles one command line, appending response lines to the output
    void handleLine(const std::string& line);

    // Drains service events into the output as "event <text>" lines
    void pumpEvents();

    const std::vector<std::string>& output() const { return output_; }
    void clearOutput() { output_.clear(); }

private:
    void reply(const std::string& text);
    void replyOk();
    void replyFail(const char* reason = "");
    void handleStatus();
    void handleBoundList();
    void handleScanStart(const std::vector<std::string>& tokens);
    void handleScanStatus();
    void handleScanResults();

    static const char* endpointToWire(ZigbeeEndpointEnum endpoint);
    static ZigbeeEndpointEnum endpointFromWire(const std::string& name);

    IZigbeeService& service_;
    std::vector<std::string> output_;
};
