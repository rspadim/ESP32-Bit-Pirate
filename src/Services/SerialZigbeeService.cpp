#include "Services/SerialZigbeeService.h"

#ifdef ARDUINO
#include <Arduino.h>
#endif

#include <cstdio>
#include <cstdlib>
#include <deque>
#include <sstream>

namespace {

constexpr uint32_t kReadTimeoutMs = 300;
constexpr size_t kMaxEvents = 32;

// Portable pause: real delay on ESP targets, no-op in native tests
void waitMs(uint32_t ms) {
#ifdef ARDUINO
    delay(ms);
#else
    (void)ms;
#endif
}

std::string toHex16(uint16_t value) {
    char buf[8];
    snprintf(buf, sizeof(buf), "0x%04X", static_cast<unsigned>(value));
    return buf;
}

std::vector<std::string> splitArgs(const std::string& line) {
    std::vector<std::string> tokens;
    std::istringstream stream(line);
    std::string token;
    while (stream >> token) {
        tokens.push_back(token);
    }
    return tokens;
}

bool parseIntArg(const std::string& token, long& out) {
    if (token.empty()) {
        return false;
    }
    char* end = nullptr;
    const long value = std::strtol(token.c_str(), &end, 10);
    if (end == nullptr || *end != '\0') {
        return false;
    }
    out = value;
    return true;
}

// Accepts "0x1A2B" or decimal
long parseHexOrDec(const std::string& token) {
    if (token.rfind("0x", 0) == 0 || token.rfind("0X", 0) == 0) {
        return std::strtol(token.c_str() + 2, nullptr, 16);
    }
    return std::strtol(token.c_str(), nullptr, 10);
}

// Always hex: used where the wire format is bare hex (e.g. PAN IDs)
long parseHex(const std::string& token) {
    return std::strtol(token.c_str(), nullptr, 16);
}

const char* endpointToWire(ZigbeeEndpointEnum endpoint) {
    switch (endpoint) {
        case ZigbeeEndpointEnum::Light:           return "light";
        case ZigbeeEndpointEnum::DimmableLight:   return "dimlight";
        case ZigbeeEndpointEnum::ColorLight:      return "colorlight";
        case ZigbeeEndpointEnum::Switch:          return "switch";
        case ZigbeeEndpointEnum::TempSensor:      return "tempsensor";
        case ZigbeeEndpointEnum::OccupancySensor: return "occupancy";
        case ZigbeeEndpointEnum::Fan:             return "fan";
        case ZigbeeEndpointEnum::Outlet:          return "outlet";
        case ZigbeeEndpointEnum::RangeExtender:   return "rangeextender";
        default:                                  return "none";
    }
}

ZigbeeEndpointEnum endpointFromWire(const std::string& name) {
    if (name == "light")           return ZigbeeEndpointEnum::Light;
    if (name == "dimlight")        return ZigbeeEndpointEnum::DimmableLight;
    if (name == "colorlight")      return ZigbeeEndpointEnum::ColorLight;
    if (name == "switch")          return ZigbeeEndpointEnum::Switch;
    if (name == "tempsensor")      return ZigbeeEndpointEnum::TempSensor;
    if (name == "occupancy")       return ZigbeeEndpointEnum::OccupancySensor;
    if (name == "fan")             return ZigbeeEndpointEnum::Fan;
    if (name == "outlet")          return ZigbeeEndpointEnum::Outlet;
    if (name == "rangeextender")   return ZigbeeEndpointEnum::RangeExtender;
    return ZigbeeEndpointEnum::None;
}

const char* roleToWire(ZigbeeRoleEnum role) {
    switch (role) {
        case ZigbeeRoleEnum::Router:    return "router";
        case ZigbeeRoleEnum::EndDevice: return "ed";
        default:                        return "coordinator";
    }
}

}  // namespace

SerialZigbeeService::SerialZigbeeService(IZigbeeTransport& transport)
    : transport_(transport) {}

bool SerialZigbeeService::ensureLink_() {
    if (linkChecked_) {
        return linkAvailable_;
    }
    linkChecked_ = true;

    transport_.begin();
    transport_.write("ping\n");

    std::string line;
    uint32_t waited = 0;
    while (waited < kReadTimeoutMs) {
        // Collect and buffer any asynchronous events seen meanwhile
        int byte = transport_.read();
        if (byte < 0) {
            waitMs(5);
            waited += 5;
            continue;
        }
        if (byte == '\n') {
            if (line == "pong") {
                linkAvailable_ = true;
                break;
            }
            if (line.rfind("event ", 0) == 0) {
                pushEvent_(line.substr(6));
            }
            line.clear();
            continue;
        }
        if (byte != '\r') {
            line.push_back(static_cast<char>(byte));
        }
    }
    if (!linkAvailable_) {
        // Module absent or silent: allow a fresh probe on the next call so a
        // bridge plugged in later gets detected
        linkChecked_ = false;
    }
    return linkAvailable_;
}

void SerialZigbeeService::pushEvent_(const std::string& text) {
    if (events_.size() >= kMaxEvents) {
        events_.pop_front();
    }
    events_.push_back(text);
}

void SerialZigbeeService::harvestEvents_() {
    std::string line;
    // Non-blocking drain of whatever already arrived
    while (transport_.available() > 0) {
        const int byte = transport_.read();
        if (byte < 0) {
            break;
        }
        if (byte == '\n') {
            if (line.rfind("event ", 0) == 0) {
                pushEvent_(line.substr(6));
            }
            line.clear();
            continue;
        }
        if (byte != '\r') {
            line.push_back(static_cast<char>(byte));
        }
    }
}

bool SerialZigbeeService::transact_(const std::string& command, std::vector<std::string>& payload) {
    payload.clear();
    if (!ensureLink_()) {
        return false;
    }

    transport_.write(command);
    transport_.write("\n");

    std::string line;
    uint32_t waited = 0;
    bool done = false;
    bool ok = false;
    while (!done && waited < kReadTimeoutMs) {
        const int byte = transport_.read();
        if (byte < 0) {
            waitMs(2);
            waited += 2;
            continue;
        }
        if (byte == '\n') {
            if (line == "ok") {
                ok = true;
                done = true;
            } else if (line.rfind("fail", 0) == 0) {
                ok = false;
                done = true;
            } else if (line.rfind("event ", 0) == 0) {
                pushEvent_(line.substr(6));
            } else if (!line.empty()) {
                payload.push_back(line);
            }
            line.clear();
            continue;
        }
        if (byte != '\r') {
            line.push_back(static_cast<char>(byte));
        }
    }
    if (!done) {
        // Link went silent mid-transaction; force a re-probe next call
        linkChecked_ = false;
        return false;
    }
    return ok;
}

bool SerialZigbeeService::isSupported() const {
    return const_cast<SerialZigbeeService*>(this)->ensureLink_();
}

bool SerialZigbeeService::setChannel(uint8_t channel) {
    if (!ZigbeeRoleEnumMapper::isValidChannel(channel)) {
        return false;
    }
    std::vector<std::string> payload;
    return transact_("channel " + std::to_string(channel), payload);
}

bool SerialZigbeeService::setEndpoint(ZigbeeEndpointEnum endpoint) {
    std::vector<std::string> payload;
    const bool ok = transact_(std::string("endpoint ") + endpointToWire(endpoint), payload);
    if (ok) {
        endpoint_ = endpoint;
    }
    return ok;
}

ZigbeeEndpointEnum SerialZigbeeService::getEndpoint() const {
    std::vector<std::string> payload;
    if (!const_cast<SerialZigbeeService*>(this)->transact_("getendpoint", payload)) {
        return endpoint_;
    }
    for (const auto& line : payload) {
        if (line.rfind("endpoint ", 0) == 0) {
            return endpointFromWire(line.substr(9));
        }
    }
    return endpoint_;
}

bool SerialZigbeeService::start(ZigbeeRoleEnum role, uint8_t channel) {
    if (!ZigbeeRoleEnumMapper::isValidChannel(channel)) {
        return false;
    }
    std::vector<std::string> payload;
    return transact_("start " + std::string(roleToWire(role))
                     + " " + std::to_string(channel), payload);
}

void SerialZigbeeService::stop() {
    std::vector<std::string> payload;
    transact_("stop", payload);
}

bool SerialZigbeeService::permitJoining(uint8_t seconds) {
    std::vector<std::string> payload;
    return transact_("permit " + std::to_string(seconds), payload);
}

bool SerialZigbeeService::sendOn(bool state, uint16_t group) {
    std::vector<std::string> payload;
    std::string cmd = state ? "on 1" : "on 0";
    if (group != 0) {
        cmd += " " + toHex16(group);
    }
    return transact_(cmd, payload);
}

bool SerialZigbeeService::sendToggle(uint16_t group) {
    std::vector<std::string> payload;
    std::string cmd = "toggle";
    if (group != 0) {
        cmd += " " + toHex16(group);
    }
    return transact_(cmd, payload);
}

bool SerialZigbeeService::sendLevel(uint8_t level, uint16_t group) {
    std::vector<std::string> payload;
    std::string cmd = "level " + std::to_string(level);
    if (group != 0) {
        cmd += " " + toHex16(group);
    }
    return transact_(cmd, payload);
}

bool SerialZigbeeService::sendColorRgb(uint8_t red, uint8_t green, uint8_t blue, uint16_t group) {
    std::vector<std::string> payload;
    std::string cmd = "rgb " + std::to_string(red) + " " + std::to_string(green)
                      + " " + std::to_string(blue);
    if (group != 0) {
        cmd += " " + toHex16(group);
    }
    return transact_(cmd, payload);
}

bool SerialZigbeeService::setSensorTemperature(float celsius) {
    std::vector<std::string> payload;
    return transact_("settemp " + std::to_string(celsius), payload);
}

bool SerialZigbeeService::setSensorHumidity(float percent) {
    std::vector<std::string> payload;
    return transact_("sethum " + std::to_string(percent), payload);
}

bool SerialZigbeeService::setOccupancyState(bool occupied) {
    std::vector<std::string> payload;
    return transact_(occupied ? "setocc 1" : "setocc 0", payload);
}

bool SerialZigbeeService::reportSensorValues() {
    std::vector<std::string> payload;
    return transact_("report", payload);
}

std::vector<std::string> SerialZigbeeService::takeEvents() {
    harvestEvents_();
    std::vector<std::string> drained;
    drained.reserve(events_.size());
    while (!events_.empty()) {
        drained.push_back(events_.front());
        events_.pop_front();
    }
    return drained;
}

std::vector<std::string> SerialZigbeeService::getBoundDeviceList() {
    std::vector<std::string> devices;
    std::vector<std::string> payload;
    if (!transact_("boundlist", payload)) {
        return devices;
    }
    for (const auto& line : payload) {
        if (line.rfind("dev ", 0) == 0) {
            devices.push_back(line.substr(4));
        }
    }
    return devices;
}

bool SerialZigbeeService::startScan(uint8_t duration) {
    if (scanning_ || duration < 1 || duration > 4) {
        return false;
    }
    std::vector<std::string> payload;
    if (!transact_("scanstart " + std::to_string(duration), payload)) {
        return false;
    }
    scanning_ = true;
    return true;
}

int16_t SerialZigbeeService::getScanStatus() {
    if (!scanning_) {
        return -2;
    }
    std::vector<std::string> payload;
    if (!transact_("scanstatus", payload)) {
        return -1;
    }
    for (const auto& line : payload) {
        if (line.rfind("scanstatus ", 0) == 0) {
            long value = -1;
            if (parseIntArg(line.substr(11), value)) {
                if (value >= 0) {
                    scanning_ = false;
                }
                return static_cast<int16_t>(value);
            }
        }
    }
    return -1;
}

std::vector<ZigbeeNetworkInfo> SerialZigbeeService::takeScanResults() {
    std::vector<ZigbeeNetworkInfo> networks;
    scanning_ = false;
    std::vector<std::string> payload;
    if (!transact_("scanresults", payload)) {
        return networks;
    }
    for (const auto& line : payload) {
        if (line.rfind("net ", 0) != 0) {
            continue;
        }
        const auto tokens = splitArgs(line);
        if (tokens.size() < 6) {
            continue;
        }
        ZigbeeNetworkInfo info;
        info.panId = static_cast<uint16_t>(parseHex(tokens[1]));
        info.channel = static_cast<uint8_t>(parseHexOrDec(tokens[2]));
        info.permitJoining = tokens[3] == "join";
        info.routerCapacity = tokens[4] == "router";
        info.endDeviceCapacity = tokens[5] == "ed";
        networks.push_back(info);
    }
    return networks;
}

bool SerialZigbeeService::factoryReset() {
    std::vector<std::string> payload;
    return transact_("reset", payload);
}

ZigbeeNetworkStatus SerialZigbeeService::getStatus() {
    ZigbeeNetworkStatus status;
    status.supported = ensureLink_();
    if (!status.supported) {
        return status;
    }

    std::vector<std::string> payload;
    if (!transact_("status", payload)) {
        return status;
    }
    for (const auto& line : payload) {
        if (line.rfind("status{", 0) != 0) {
            continue;
        }
        const auto body = line.substr(7, line.size() - 8);  // strip status{...}
        for (const auto& field : splitArgs(body)) {
            const auto eq = field.find('=');
            if (eq == std::string::npos) {
                continue;
            }
            const std::string key = field.substr(0, eq);
            const std::string value = field.substr(eq + 1);
            if (key == "started") {
                status.started = value == "1";
            } else if (key == "connected") {
                status.connected = value == "1";
            } else if (key == "role") {
                if (value == "ROUTER") {
                    status.role = ZigbeeRoleEnum::Router;
                } else if (value == "ENDDEVICE") {
                    status.role = ZigbeeRoleEnum::EndDevice;
                } else {
                    status.role = ZigbeeRoleEnum::Coordinator;
                }
            } else if (key == "channel") {
                long channel = 15;
                if (parseIntArg(value, channel)) {
                    status.channel = static_cast<uint8_t>(channel);
                }
            } else if (key == "panid") {
                status.panId = static_cast<uint16_t>(parseHexOrDec(value));
            } else if (key == "endpoint") {
                endpoint_ = endpointFromWire(value);
            }
        }
    }
    return status;
}
