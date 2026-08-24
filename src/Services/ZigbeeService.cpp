#include "Services/ZigbeeService.h"

#if defined(ZIGBEE_MODE_ED) || defined(ZIGBEE_MODE_ZCZR)
#include <cstdio>
#include <memory>
#include <string>
#include <vector>

#include "Zigbee.h"
#include "esp_zigbee_core.h"
#endif

// Out-of-line so the unique_ptr members can hold forward-declared endpoint
// types (complete types are visible above in Zigbee builds)
ZigbeeService::ZigbeeService() = default;
ZigbeeService::~ZigbeeService() = default;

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
    // Create the selected HA endpoint on EP 1 before begin(); the object must
    // stay alive while the stack runs. An endpoint swap releases the previous
    // object here.
    if (endpoint_ == ZigbeeEndpointEnum::Light && !light_) {
        switch_.reset();
        light_ = std::make_unique<ZigbeeLight>(1);
        Zigbee.addEndpoint(light_.get());
    } else if (endpoint_ == ZigbeeEndpointEnum::Switch && !switch_) {
        light_.reset();
        switch_ = std::make_unique<ZigbeeSwitch>(1);
        Zigbee.addEndpoint(switch_.get());
    }
#if defined(ZIGBEE_MODE_ED)
    // End-device firmware only supports the sleepy end-device role
    if (role_ != ZigbeeRoleEnum::EndDevice) {
        return false;
    }
    const zigbee_role_t target = ZIGBEE_END_DEVICE;
#elif defined(ZIGBEE_MODE_ZCZR)
    // Coordinator/router firmware cannot run as an end device
    if (role_ == ZigbeeRoleEnum::EndDevice) {
        return false;
    }
    const zigbee_role_t target =
        (role_ == ZigbeeRoleEnum::Coordinator) ? ZIGBEE_COORDINATOR : ZIGBEE_ROUTER;
#endif
    if (!Zigbee.begin(target)) {
        return false;
    }
    started_ = true;
    activeEndpoint_ = endpoint_;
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

bool ZigbeeService::setEndpoint(ZigbeeEndpointEnum endpoint) {
    endpoint_ = endpoint;
    return true;
}

ZigbeeEndpointEnum ZigbeeService::getEndpoint() const {
    return endpoint_;
}

bool ZigbeeService::start(ZigbeeRoleEnum role, uint8_t channel) {
    if (!ZigbeeRoleEnumMapper::isValidChannel(channel)) {
        return false;
    }
#if defined(ZIGBEE_MODE_ED) || defined(ZIGBEE_MODE_ZCZR)
    if (started_ && (role != role_ || channel != channel_ || endpoint_ != activeEndpoint_)) {
        // Role/channel/endpoint changes require a stack restart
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
    scanning_ = false;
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

bool ZigbeeService::sendOn(bool state) {
#if defined(ZIGBEE_MODE_ED) || defined(ZIGBEE_MODE_ZCZR)
    if (!started_ || endpoint_ != ZigbeeEndpointEnum::Switch || !switch_) {
        return false;
    }
    if (state) {
        switch_->lightOn();
    } else {
        switch_->lightOff();
    }
    return true;
#else
    (void)state;
    return false;
#endif
}

bool ZigbeeService::sendToggle() {
#if defined(ZIGBEE_MODE_ED) || defined(ZIGBEE_MODE_ZCZR)
    if (!started_ || endpoint_ != ZigbeeEndpointEnum::Switch || !switch_) {
        return false;
    }
    switch_->lightToggle();
    return true;
#else
    return false;
#endif
}

std::vector<std::string> ZigbeeService::getBoundDeviceList() {
    std::vector<std::string> devices;
#if defined(ZIGBEE_MODE_ED) || defined(ZIGBEE_MODE_ZCZR)
    ZigbeeEP* ep = nullptr;
    if (endpoint_ == ZigbeeEndpointEnum::Light && light_) {
        ep = light_.get();
    } else if (endpoint_ == ZigbeeEndpointEnum::Switch && switch_) {
        ep = switch_.get();
    }
    if (ep == nullptr) {
        return devices;
    }
    char addr[8];
    for (const zb_device_params_t* device : ep->getBoundDevices()) {
        snprintf(addr, sizeof(addr), "0x%04X", static_cast<unsigned>(device->short_addr));
        devices.emplace_back(addr);
    }
#endif
    return devices;
}

bool ZigbeeService::startScan(uint8_t duration) {
#if defined(ZIGBEE_MODE_ED) || defined(ZIGBEE_MODE_ZCZR)
    if (!started_ || scanning_ || duration < 1 || duration > 4) {
        return false;
    }
    Zigbee.scanNetworks(ESP_ZB_TRANSCEIVER_ALL_CHANNELS_MASK, duration);
    scanning_ = true;
    return true;
#else
    (void)duration;
    return false;
#endif
}

int16_t ZigbeeService::getScanStatus() {
#if defined(ZIGBEE_MODE_ED) || defined(ZIGBEE_MODE_ZCZR)
    // Core reports -2 when no scan was ever started, -1 while running,
    // otherwise the number of networks found
    return Zigbee.scanComplete();
#else
    return -2;
#endif
}

std::vector<ZigbeeNetworkInfo> ZigbeeService::takeScanResults() {
    std::vector<ZigbeeNetworkInfo> networks;
#if defined(ZIGBEE_MODE_ED) || defined(ZIGBEE_MODE_ZCZR)
    const int16_t status = Zigbee.scanComplete();
    const zigbee_scan_result_t* results = (status > 0) ? Zigbee.getScanResult() : nullptr;
    if (results != nullptr) {
        networks.reserve(static_cast<size_t>(status));
        for (int16_t i = 0; i < status; ++i) {
            const zigbee_scan_result_t& net = results[i];
            ZigbeeNetworkInfo info;
            info.panId = net.short_pan_id;
            info.channel = net.logic_channel;
            info.permitJoining = net.permit_joining;
            info.routerCapacity = net.router_capacity;
            info.endDeviceCapacity = net.end_device_capacity;
            networks.push_back(info);
        }
    }
    // Scan cycle is over either way: allow a new startScan()
    scanning_ = false;
#endif
    return networks;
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
