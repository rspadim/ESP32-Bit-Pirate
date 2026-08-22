#pragma once

#include <cstdint>
#include <vector>

#include "Interfaces/IZigbeeService.h"

class FakeZigbeeService final : public IZigbeeService {
public:
    // Configurable results
    bool startResult = true;
    bool permitResult = true;
    bool resetResult = true;
    bool setChannelResult = true;
    bool supportedFlag = true;

    // Configurable reported status
    ZigbeeNetworkStatus status;

    // Recorded calls
    uint32_t startCalls = 0;
    uint32_t stopCalls = 0;
    uint32_t permitCalls = 0;
    uint32_t resetCalls = 0;
    uint32_t setChannelCalls = 0;

    std::vector<ZigbeeRoleEnum> startRoles;
    std::vector<uint8_t> startChannels;
    std::vector<uint8_t> permitSeconds;
    std::vector<uint8_t> channelsSet;

    FakeZigbeeService() { status.supported = true; }

    bool setChannel(uint8_t channel) override {
        ++setChannelCalls;
        channelsSet.push_back(channel);
        if (setChannelResult) status.channel = channel;
        return setChannelResult;
    }

    bool start(ZigbeeRoleEnum role, uint8_t channel) override {
        ++startCalls;
        startRoles.push_back(role);
        startChannels.push_back(channel);
        if (startResult) {
            status.started = true;
            status.role = role;
            status.channel = channel;
        }
        return startResult;
    }

    void stop() override {
        ++stopCalls;
        status.started = false;
        status.connected = false;
    }

    bool permitJoining(uint8_t seconds) override {
        ++permitCalls;
        permitSeconds.push_back(seconds);
        return permitResult;
    }

    bool factoryReset() override {
        ++resetCalls;
        return resetResult;
    }

    ZigbeeNetworkStatus getStatus() override { return status; }

    bool isSupported() const override { return supportedFlag; }
};
