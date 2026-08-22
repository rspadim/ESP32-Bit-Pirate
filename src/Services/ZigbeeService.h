#pragma once

#include "Interfaces/IZigbeeService.h"

class ZigbeeService : public IZigbeeService {
public:
    bool setChannel(uint8_t channel) override;
    bool start(ZigbeeRoleEnum role, uint8_t channel) override;
    void stop() override;
    bool permitJoining(uint8_t seconds) override;
    bool factoryReset() override;
    ZigbeeNetworkStatus getStatus() override;
    bool isSupported() const override;

private:
#if CONFIG_ZB_ENABLED
    bool ensureStarted_();
#endif

    bool started_ = false;
    ZigbeeRoleEnum role_ = ZigbeeRoleEnum::Coordinator;
    uint8_t channel_ = 15;
};
