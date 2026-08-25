#pragma once

#include <string>

// Byte transport between the host tool and the Zigbee UART bridge module.
// Abstracted so SerialZigbeeService stays testable without hardware.
class IZigbeeTransport {
public:
    virtual ~IZigbeeTransport() = default;

    // Opens the link (no-op when already open)
    virtual void begin() = 0;
    // Closes the link
    virtual void end() = 0;

    // Bytes waiting to be read
    virtual int available() = 0;
    // Reads one byte (-1 when nothing available)
    virtual int read() = 0;
    // Sends raw bytes
    virtual void write(const std::string& data) = 0;
};
