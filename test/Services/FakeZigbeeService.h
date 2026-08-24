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
    bool setEndpointResult = true;
    bool sendResult = true;
    bool startScanResult = true;
    bool supportedFlag = true;

    // Configurable reported status
    ZigbeeNetworkStatus status;

    // Configurable device list / scan data
    std::vector<std::string> boundList;
    std::vector<int16_t> scanStatusQueue; // one entry per getScanStatus() call
    std::vector<ZigbeeNetworkInfo> scanResults;

    // Recorded calls
    uint32_t startCalls = 0;
    uint32_t stopCalls = 0;
    uint32_t permitCalls = 0;
    uint32_t resetCalls = 0;
    uint32_t setChannelCalls = 0;
    uint32_t setEndpointCalls = 0;
    uint32_t sendOnCalls = 0;
    uint32_t toggleCalls = 0;
    uint32_t getBoundListCalls = 0;
    uint32_t startScanCalls = 0;
    uint32_t getScanStatusCalls = 0;
    uint32_t takeScanResultsCalls = 0;

    std::vector<ZigbeeRoleEnum> startRoles;
    std::vector<uint8_t> startChannels;
    std::vector<uint8_t> permitSeconds;
    std::vector<uint8_t> channelsSet;
    std::vector<ZigbeeEndpointEnum> endpointsSet;
    std::vector<bool> onStates;
    std::vector<uint8_t> startScanDurations;

    ZigbeeEndpointEnum endpointState = ZigbeeEndpointEnum::None;

    FakeZigbeeService() { status.supported = true; }

    bool setChannel(uint8_t channel) override {
        ++setChannelCalls;
        channelsSet.push_back(channel);
        if (setChannelResult) status.channel = channel;
        return setChannelResult;
    }

    bool setEndpoint(ZigbeeEndpointEnum endpoint) override {
        ++setEndpointCalls;
        endpointsSet.push_back(endpoint);
        if (setEndpointResult) endpointState = endpoint;
        return setEndpointResult;
    }

    ZigbeeEndpointEnum getEndpoint() const override { return endpointState; }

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

    bool sendOn(bool state) override {
        ++sendOnCalls;
        onStates.push_back(state);
        return sendResult;
    }

    bool sendToggle() override {
        ++toggleCalls;
        return sendResult;
    }

    std::vector<std::string> getBoundDeviceList() override {
        ++getBoundListCalls;
        return boundList;
    }

    bool startScan(uint8_t duration) override {
        ++startScanCalls;
        startScanDurations.push_back(duration);
        return startScanResult;
    }

    int16_t getScanStatus() override {
        ++getScanStatusCalls;
        if (scanStatusQueue.empty()) return -1;
        const int16_t value = scanStatusQueue.front();
        scanStatusQueue.erase(scanStatusQueue.begin());
        return value;
    }

    std::vector<ZigbeeNetworkInfo> takeScanResults() override {
        ++takeScanResultsCalls;
        return scanResults;
    }

    bool factoryReset() override {
        ++resetCalls;
        return resetResult;
    }

    ZigbeeNetworkStatus getStatus() override { return status; }

    bool isSupported() const override { return supportedFlag; }
};
