#include "Bridge/ZigbeeBridgeCore.h"

#include <cstdio>
#include <cstdlib>
#include <sstream>

namespace {

std::vector<std::string> tokenize(const std::string& line) {
    std::vector<std::string> tokens;
    std::istringstream stream(line);
    std::string token;
    while (stream >> token) {
        tokens.push_back(token);
    }
    return tokens;
}

long parseIntArg(const std::string& token) {
    return std::strtol(token.c_str(), nullptr, 10);
}

uint16_t parseHexOrDec16(const std::string& token) {
    if (token.rfind("0x", 0) == 0 || token.rfind("0X", 0) == 0) {
        return static_cast<uint16_t>(std::strtol(token.c_str() + 2, nullptr, 16));
    }
    return static_cast<uint16_t>(std::strtol(token.c_str(), nullptr, 10));
}

}  // namespace

ZigbeeBridgeCore::ZigbeeBridgeCore(IZigbeeService& service)
    : service_(service) {}

const char* ZigbeeBridgeCore::endpointToWire(ZigbeeEndpointEnum endpoint) {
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

ZigbeeEndpointEnum ZigbeeBridgeCore::endpointFromWire(const std::string& name) {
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

void ZigbeeBridgeCore::reply(const std::string& text) {
    output_.push_back(text);
}

void ZigbeeBridgeCore::replyOk() {
    reply("ok");
}

void ZigbeeBridgeCore::replyFail(const char* reason) {
    std::string line = "fail";
    if (reason != nullptr && reason[0] != '\0') {
        line += " ";
        line += reason;
    }
    reply(line);
}

void ZigbeeBridgeCore::pumpEvents() {
    for (const auto& event : service_.takeEvents()) {
        reply("event " + event);
    }
}

void ZigbeeBridgeCore::handleStatus() {
    const auto status = service_.getStatus();
    std::ostringstream out;
    out << "status{supported=" << (status.supported ? 1 : 0)
        << " started=" << (status.started ? 1 : 0)
        << " connected=" << (status.connected ? 1 : 0)
        << " role=" << ZigbeeRoleEnumMapper::toString(status.role)
        << " endpoint=" << endpointToWire(service_.getEndpoint())
        << " channel=" << static_cast<int>(status.channel);
    char pan[16];
    snprintf(pan, sizeof(pan), " panid=0x%04X}", static_cast<unsigned>(status.panId));
    out << pan;
    reply(out.str());
    replyOk();
}

void ZigbeeBridgeCore::handleBoundList() {
    for (const auto& address : service_.getBoundDeviceList()) {
        reply("dev " + address);
    }
    replyOk();
}

void ZigbeeBridgeCore::handleScanStart(const std::vector<std::string>& tokens) {
    if (tokens.size() < 2) {
        replyFail("duration");
        return;
    }
    service_.startScan(static_cast<uint8_t>(parseIntArg(tokens[1])))
        ? replyOk()
        : replyFail("scan");
}

void ZigbeeBridgeCore::handleScanStatus() {
    // The underlying service already reports -2 (never started),
    // -1 (running) or >=0 (networks found): pass through untouched
    const int16_t value = service_.getScanStatus();
    reply("scanstatus " + std::to_string(value));
    replyOk();
}

void ZigbeeBridgeCore::handleScanResults() {
    for (const auto& network : service_.takeScanResults()) {
        char row[48];
        snprintf(row, sizeof(row), "net %04X %u %s %s %s",
                 static_cast<unsigned>(network.panId),
                 static_cast<unsigned>(network.channel),
                 network.permitJoining ? "join" : "nojoin",
                 network.routerCapacity ? "router" : "norouter",
                 network.endDeviceCapacity ? "ed" : "noed");
        reply(row);
    }
    replyOk();
}

void ZigbeeBridgeCore::handleLine(const std::string& line) {
    const auto tokens = tokenize(line);
    if (tokens.empty()) {
        return;
    }
    const std::string cmd = tokens[0];

    if (cmd == "ping") {
        reply("pong");
    } else if (cmd == "status") {
        handleStatus();
    } else if (cmd == "channel" && tokens.size() >= 2) {
        service_.setChannel(static_cast<uint8_t>(parseIntArg(tokens[1]))) ? replyOk() : replyFail();
    } else if (cmd == "endpoint" && tokens.size() >= 2) {
        service_.setEndpoint(endpointFromWire(tokens[1])) ? replyOk() : replyFail();
    } else if (cmd == "start" && tokens.size() >= 3) {
        // The ZCZR bridge image cannot serve the End Device role
        if (tokens[1] == "coordinator") {
            service_.start(ZigbeeRoleEnum::Coordinator, static_cast<uint8_t>(parseIntArg(tokens[2])))
                ? replyOk() : replyFail();
        } else if (tokens[1] == "router") {
            service_.start(ZigbeeRoleEnum::Router, static_cast<uint8_t>(parseIntArg(tokens[2])))
                ? replyOk() : replyFail();
        } else {
            replyFail("role needs ED image");
        }
    } else if (cmd == "stop") {
        service_.stop();
        replyOk();
    } else if (cmd == "permit" && tokens.size() >= 2) {
        service_.permitJoining(static_cast<uint8_t>(parseIntArg(tokens[1]))) ? replyOk() : replyFail();
    } else if (cmd == "on" && tokens.size() >= 2) {
        const uint16_t group = tokens.size() >= 3 ? parseHexOrDec16(tokens[2]) : 0;
        service_.sendOn(tokens[1] == "1", group) ? replyOk() : replyFail();
    } else if (cmd == "toggle") {
        const uint16_t group = tokens.size() >= 2 ? parseHexOrDec16(tokens[1]) : 0;
        service_.sendToggle(group) ? replyOk() : replyFail();
    } else if (cmd == "level" && tokens.size() >= 2) {
        const uint16_t group = tokens.size() >= 3 ? parseHexOrDec16(tokens[2]) : 0;
        service_.sendLevel(static_cast<uint8_t>(parseIntArg(tokens[1])), group) ? replyOk() : replyFail();
    } else if (cmd == "rgb" && tokens.size() >= 4) {
        const uint16_t group = tokens.size() >= 5 ? parseHexOrDec16(tokens[4]) : 0;
        service_.sendColorRgb(static_cast<uint8_t>(parseIntArg(tokens[1])),
                              static_cast<uint8_t>(parseIntArg(tokens[2])),
                              static_cast<uint8_t>(parseIntArg(tokens[3])), group)
            ? replyOk() : replyFail();
    } else if (cmd == "settemp" && tokens.size() >= 2) {
        service_.setSensorTemperature(strtof(tokens[1].c_str(), nullptr)) ? replyOk() : replyFail();
    } else if (cmd == "sethum" && tokens.size() >= 2) {
        service_.setSensorHumidity(strtof(tokens[1].c_str(), nullptr)) ? replyOk() : replyFail();
    } else if (cmd == "setocc" && tokens.size() >= 2) {
        service_.setOccupancyState(tokens[1] == "1") ? replyOk() : replyFail();
    } else if (cmd == "report") {
        service_.reportSensorValues() ? replyOk() : replyFail();
    } else if (cmd == "boundlist") {
        handleBoundList();
    } else if (cmd == "scanstart") {
        handleScanStart(tokens);
    } else if (cmd == "scanstatus") {
        handleScanStatus();
    } else if (cmd == "scanresults") {
        handleScanResults();
    } else if (cmd == "reset") {
        service_.factoryReset();
        replyOk();
    } else {
        replyFail("unknown");
    }

    pumpEvents();
}
