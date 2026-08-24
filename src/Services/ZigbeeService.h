#pragma once

#include "Interfaces/IZigbeeService.h"

#if defined(ZIGBEE_MODE_ED) || defined(ZIGBEE_MODE_ZCZR)
#include <memory>

// Endpoint classes from the Arduino Zigbee core; only forward-declared here,
// full definitions stay in ZigbeeService.cpp
class ZigbeeLight;
class ZigbeeSwitch;
#endif

class ZigbeeService : public IZigbeeService {
public:
    // Members use std::unique_ptr to forward-declared endpoint classes;
    // deleting copy/move keeps those types incomplete in including TUs.
    // Construction/destruction are defined out-of-line for the same reason.
    ZigbeeService();
    ZigbeeService(const ZigbeeService&) = delete;
    ZigbeeService& operator=(const ZigbeeService&) = delete;
    ~ZigbeeService() override;

    bool setChannel(uint8_t channel) override;
    bool setEndpoint(ZigbeeEndpointEnum endpoint) override;
    ZigbeeEndpointEnum getEndpoint() const override;
    bool start(ZigbeeRoleEnum role, uint8_t channel) override;
    void stop() override;
    bool permitJoining(uint8_t seconds) override;
    bool sendOn(bool state) override;
    bool sendToggle() override;
    std::vector<std::string> getBoundDeviceList() override;
    bool startScan(uint8_t duration) override;
    int16_t getScanStatus() override;
    std::vector<ZigbeeNetworkInfo> takeScanResults() override;
    bool factoryReset() override;
    ZigbeeNetworkStatus getStatus() override;
    bool isSupported() const override;

private:
#if defined(ZIGBEE_MODE_ED) || defined(ZIGBEE_MODE_ZCZR)
    bool ensureStarted_();
#endif

    bool started_ = false;
    ZigbeeRoleEnum role_ = ZigbeeRoleEnum::Coordinator;
    uint8_t channel_ = 15;
    ZigbeeEndpointEnum endpoint_ = ZigbeeEndpointEnum::None;

#if defined(ZIGBEE_MODE_ED) || defined(ZIGBEE_MODE_ZCZR)
    // Endpoint the running stack was actually started with (endpoint_ may
    // hold a pending change until the next start applies it)
    ZigbeeEndpointEnum activeEndpoint_ = ZigbeeEndpointEnum::None;
    // HA endpoint objects exposed on EP 1; owned here, registered in the
    // Zigbee core before begin()
    std::unique_ptr<ZigbeeLight> light_;
    std::unique_ptr<ZigbeeSwitch> switch_;
    // Active scan state (results live inside the Zigbee core until taken)
    bool scanning_ = false;
#endif
};
