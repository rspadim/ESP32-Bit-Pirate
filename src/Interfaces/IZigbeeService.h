#pragma once

#include <cstdint>

// Role of the node inside a Zigbee network
#include "Enums/ZigbeeRoleEnum.h"

struct ZigbeeNetworkStatus {
    bool started = false;
    bool supported = false;
    bool connected = false;
    ZigbeeRoleEnum role = ZigbeeRoleEnum::Coordinator;
    uint8_t channel = 15;
    uint16_t panId = 0;
};

class IZigbeeService {
public:
    virtual ~IZigbeeService() = default;

    // Sets the primary channel used at next start (11..26)
    virtual bool setChannel(uint8_t channel) = 0;

    // Starts the stack in the given role on the given channel (11..26)
    virtual bool start(ZigbeeRoleEnum role, uint8_t channel) = 0;

    // Stops the stack and releases the radio
    virtual void stop() = 0;

    // Opens the network for new devices to join (coordinator/router)
    virtual bool permitJoining(uint8_t seconds) = 0;

    // Erases network state and reboots
    virtual bool factoryReset() = 0;

    virtual ZigbeeNetworkStatus getStatus() = 0;

    // False when the running chip has no 802.15.4 radio
    virtual bool isSupported() const = 0;
};
