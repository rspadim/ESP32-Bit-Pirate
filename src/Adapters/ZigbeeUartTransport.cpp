#include "Adapters/ZigbeeUartTransport.h"

#include <Arduino.h>

#include "States/GlobalState.h"

void ZigbeeUartTransport::begin() {
    if (begun_) {
        return;
    }
    auto& state = GlobalState::getInstance();
    const uint8_t rx = state.getUartRxPin();
    const uint8_t tx = state.getUartTxPin();

    Serial1.end();
    gpio_reset_pin(static_cast<gpio_num_t>(rx));
    gpio_reset_pin(static_cast<gpio_num_t>(tx));
    Serial1.begin(baud_, SERIAL_8N1, rx, tx);
    begun_ = true;
}

void ZigbeeUartTransport::end() {
    if (!begun_) {
        return;
    }
    Serial1.end();
    begun_ = false;
}

int ZigbeeUartTransport::available() {
    return begun_ ? Serial1.available() : 0;
}

int ZigbeeUartTransport::read() {
    return begun_ ? Serial1.read() : -1;
}

void ZigbeeUartTransport::write(const std::string& data) {
    if (begun_) {
        Serial1.write(reinterpret_cast<const uint8_t*>(data.data()), data.size());
        Serial1.flush();
    }
}
