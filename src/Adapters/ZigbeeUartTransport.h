#pragma once

#include "Interfaces/IZigbeeTransport.h"

// Serial link to the Zigbee bridge module over the expander UART.
// Uses the pins configured in GlobalState (same connector as Expander mode).
class ZigbeeUartTransport final : public IZigbeeTransport {
public:
    ZigbeeUartTransport(uint32_t baud = 115200) : baud_(baud) {}

    void begin() override;
    void end() override;

    int available() override;
    int read() override;
    void write(const std::string& data) override;

private:
    uint32_t baud_;
    bool begun_ = false;
};
