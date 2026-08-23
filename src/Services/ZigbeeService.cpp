#include "Services/ZigbeeService.h"

#if defined(ZIGBEE_MODE_ED) || defined(ZIGBEE_MODE_ZCZR)
#include "Zigbee.h"
#include "esp_zigbee_core.h"
#endif

bool ZigbeeService::isSupported() const {
#if defined(ZIGBEE_MODE_ED) || defined(ZIGBEE_MODE_ZCZR)
    return true;
#else
    return false;
#endif
}

#if defined(ZIGBEE_MODE_ED) || defined(ZIGBEE_MODE_ZCZR)
bool ZigbeeService::ensureStarted_() {
    if (started_) {
        return true;
    }
    // Single-channel mask for the configured primary channel (11..26)
    Zigbee.setPrimaryChannelMask(1UL << channel_);
    const zigbee_role_t target =
        (role_ == ZigbeeRoleEnum::Coordinator) ? ZIGBEE_COORDINATOR : ZIGBEE_ROUTER;
    if (!Zigbee.begin(target)) {
        return false;
    }
    started_ = true;
    return true;
}
#endif

bool ZigbeeService::setChannel(uint8_t channel) {
    if (!ZigbeeRoleEnumMapper::isValidChannel(channel)) {
        return false;
    }
    channel_ = channel;
    return true;
}

bool ZigbeeService::start(ZigbeeRoleEnum role, uint8_t channel) {
    if (!ZigbeeRoleEnumMapper::isValidChannel(channel)) {
        return false;
    }
#if defined(ZIGBEE_MODE_ED) || defined(ZIGBEE_MODE_ZCZR)
    if (started_ && (role != role_ || channel != channel_)) {
        // Role/channel changes require a stack restart
        stop();
    }
    role_ = role;
    channel_ = channel;
    return ensureStarted_();
#else
    (void)role;
    (void)channel;
    return false;
#endif
}

void ZigbeeService::stop() {
#if defined(ZIGBEE_MODE_ED) || defined(ZIGBEE_MODE_ZCZR)
    if (started_) {
        Zigbee.stop();
        started_ = false;
    }
#endif
}

bool ZigbeeService::permitJoining(uint8_t seconds) {
#if defined(ZIGBEE_MODE_ED) || defined(ZIGBEE_MODE_ZCZR)
    if (!started_) {
        return false;
    }
    Zigbee.openNetwork(seconds);
    return true;
#else
    (void)seconds;
    return false;
#endif
}

bool ZigbeeService::factoryReset() {
#if defined(ZIGBEE_MODE_ED) || defined(ZIGBEE_MODE_ZCZR)
    stop();
    Zigbee.factoryReset();
    return true;
#else
    return false;
#endif
}

ZigbeeNetworkStatus ZigbeeService::getStatus() {
    ZigbeeNetworkStatus status;
    status.supported = isSupported();
    status.started = started_;
    status.role = role_;
    status.channel = channel_;
#if defined(ZIGBEE_MODE_ED) || defined(ZIGBEE_MODE_ZCZR)
    status.connected = started_ ? Zigbee.connected() : false;
    if (status.connected) {
        status.panId = static_cast<uint16_t>(esp_zb_get_pan_id());
    }
#endif
    return status;
}
