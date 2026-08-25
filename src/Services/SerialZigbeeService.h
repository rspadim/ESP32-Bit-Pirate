#pragma once

#include <deque>
#include <string>
#include <vector>

#include "Interfaces/IZigbeeService.h"
#include "Interfaces/IZigbeeTransport.h"

// IZigbeeService implementation that drives an external Zigbee UART bridge
// module (see the c6-zigbee-uart-bridge firmware environment) over a line
// based protocol instead of a local radio.
//
// Wire protocol (lines, '\n' terminated):
//   Host -> Bridge : one command per line
//   Bridge -> Host : zero or more payload lines, always closed by "ok" or
//                    "fail [reason]"; "event <text>" lines may appear at any
//                    time and are buffered for takeEvents()
class SerialZigbeeService final : public IZigbeeService {
public:
    explicit SerialZigbeeService(IZigbeeTransport& transport);
    SerialZigbeeService(const SerialZigbeeService&) = delete;
    SerialZigbeeService& operator=(const SerialZigbeeService&) = delete;

    bool setChannel(uint8_t channel) override;
    bool setEndpoint(ZigbeeEndpointEnum endpoint) override;
    ZigbeeEndpointEnum getEndpoint() const override;
    bool start(ZigbeeRoleEnum role, uint8_t channel) override;
    void stop() override;
    bool permitJoining(uint8_t seconds) override;
    bool sendOn(bool state, uint16_t group) override;
    bool sendToggle(uint16_t group) override;
    bool sendLevel(uint8_t level, uint16_t group) override;
    bool sendColorRgb(uint8_t red, uint8_t green, uint8_t blue, uint16_t group) override;
    bool setSensorTemperature(float celsius) override;
    bool setSensorHumidity(float percent) override;
    bool setOccupancyState(bool occupied) override;
    bool reportSensorValues() override;
    std::vector<std::string> takeEvents() override;
    std::vector<std::string> getBoundDeviceList() override;
    bool startScan(uint8_t duration) override;
    int16_t getScanStatus() override;
    std::vector<ZigbeeNetworkInfo> takeScanResults() override;
    bool factoryReset() override;
    ZigbeeNetworkStatus getStatus() override;
    bool isSupported() const override;

private:
    // One command transaction: collects payload lines until ok/fail
    bool transact_(const std::string& command, std::vector<std::string>& payload);
    // Opens the link and probes the module once; caches the outcome
    bool ensureLink_();
    // Drains pending "event ..." lines into the local buffer
    void harvestEvents_();
    void pushEvent_(const std::string& text);

    IZigbeeTransport& transport_;
    bool linkChecked_ = false;
    bool linkAvailable_ = false;
    bool scanning_ = false;
    ZigbeeEndpointEnum endpoint_ = ZigbeeEndpointEnum::None;
    std::deque<std::string> events_;
};
