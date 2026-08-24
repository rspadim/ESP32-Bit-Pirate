#include "ZigbeeController.h"
#include <iomanip>
#include <sstream>

/*
Constructor
*/
ZigbeeController::ZigbeeController(
    ITerminalView& terminalView,
    IInput& terminalInput,
    IDeviceView& deviceView,
    IUtilityService& utilityService,
    IZigbeeService& zigbeeService,
    ArgTransformer& argTransformer,
    UserInputManager& userInputManager,
    HelpShell& helpShell
)
    : terminalView(terminalView),
      terminalInput(terminalInput),
      deviceView(deviceView),
      utilityService(utilityService),
      zigbeeService(zigbeeService),
      argTransformer(argTransformer),
      userInputManager(userInputManager),
      helpShell(helpShell)
{}

/*
Entry point for zigbee command
*/
void ZigbeeController::handleCommand(const TerminalCommand& cmd) {
    const auto& root = cmd.getRoot();

    if (root == "start") handleStart(cmd);
    else if (root == "stop") handleStop();
    else if (root == "status") handleStatus();
    else if (root == "channel") handleChannel(cmd);
    else if (root == "permit") handlePermit(cmd);
    else if (root == "device") handleDevice(cmd);
    else if (root == "on" || root == "off" || root == "toggle") handleOnOff(cmd);
    else if (root == "devices") handleDevices();
    else if (root == "scan") handleScan(cmd);
    else if (root == "reset") handleReset();
    else if (root == "config") handleConfig();
    else handleHelp();
}

/*
Ensure configured
*/
void ZigbeeController::ensureConfigured() {
    if (!configured) {
        configured = true;
        if (!zigbeeService.isSupported()) {
            terminalView.println("Zigbee requires an 802.15.4 radio (ESP32-C6/H2/C5).");
            terminalView.println("This chip has no Zigbee radio. Build for a supported target.");
            return;
        }
        terminalView.println("Zigbee mode. Type 'help' to list commands.");
    }
}

/*
Ensure released
*/
void ZigbeeController::ensureReleased() {
    if (zigbeeService.isSupported()) {
        zigbeeService.stop();
    }
    configured = false;
}

/*
Ensure ready for radio commands
*/
bool ZigbeeController::ensureReadyForRadio_() {
    ensureConfigured();
    return zigbeeService.isSupported();
}

/*
Handle start command: start [coordinator|router|enddevice]
*/
void ZigbeeController::handleStart(const TerminalCommand& cmd) {
    if (!ensureReadyForRadio_()) {
        return;
    }

    const std::string roleRaw = argTransformer.toLower(cmd.getSubcommand());
    ZigbeeRoleEnum role = ZigbeeRoleEnum::Coordinator;
    if (!roleRaw.empty() && !parseRole(roleRaw, role)) {
        terminalView.println("Unknown role. Usage: start [coordinator|router|enddevice]");
        return;
    }

    const uint8_t channel = zigbeeService.getStatus().channel;
    terminalView.print("Starting Zigbee as " + ZigbeeRoleEnumMapper::toString(role));
    terminalView.println(" on channel " + std::to_string(channel) + "...");

    if (!zigbeeService.start(role, channel)) {
        terminalView.println("Failed to start the Zigbee stack.");
        // EndDevice mode is only compiled into the dedicated ED image
        if (role == ZigbeeRoleEnum::EndDevice) {
            terminalView.println("EndDevice role requires the c6-devkit-ed firmware.");
        }
        return;
    }

    // Coordinator opens the network briefly by default; keep it open
    if (role == ZigbeeRoleEnum::Coordinator) {
        zigbeeService.permitJoining(180);
    }
    printStatusLine();
}

/*
Handle stop command
*/
void ZigbeeController::handleStop() {
    if (!ensureReadyForRadio_()) {
        return;
    }
    zigbeeService.stop();
    terminalView.println("Zigbee stack stopped.");
}

/*
Handle status command
*/
void ZigbeeController::handleStatus() {
    ensureConfigured();
    printStatusLine();
}

/*
Handle channel command: channel <11..26>
*/
void ZigbeeController::handleChannel(const TerminalCommand& cmd) {
    if (!ensureReadyForRadio_()) {
        return;
    }

    int channel = -1;
    if (!argTransformer.parseInt(cmd.getSubcommand(), channel)) {
        terminalView.println("Usage: channel <11-26>");
        return;
    }
    if (!ZigbeeRoleEnumMapper::isValidChannel(channel)) {
        terminalView.println("Invalid channel. Valid range is 11..26.");
        return;
    }

    const auto status = zigbeeService.getStatus();
    if (status.started && status.channel != static_cast<uint8_t>(channel)) {
        terminalView.println("Channel applies after 'stop' + 'start'.");
    }
    zigbeeService.setChannel(static_cast<uint8_t>(channel));
    terminalView.println("Primary channel set to " + std::to_string(channel) + ".");
}

/*
Handle permit command: permit [seconds]
*/
void ZigbeeController::handlePermit(const TerminalCommand& cmd) {
    if (!ensureReadyForRadio_()) {
        return;
    }

    int seconds = 60;
    const auto status = zigbeeService.getStatus();
    if (!argTransformer.parseInt(cmd.getSubcommand(), seconds) || seconds <= 0) {
        seconds = 60;
    }

    if (!zigbeeService.permitJoining(static_cast<uint8_t>(seconds))) {
        terminalView.println("Cannot open network. Is the stack started in coordinator/router mode?");
        return;
    }
    terminalView.println("Network open for joining devices for " + std::to_string(seconds) + "s.");
}

/*
Handle device command: device <none|light|switch>
*/
void ZigbeeController::handleDevice(const TerminalCommand& cmd) {
    if (!ensureReadyForRadio_()) {
        return;
    }

    const std::string name = argTransformer.toLower(cmd.getSubcommand());
    ZigbeeEndpointEnum endpoint;
    if (name == "light") {
        endpoint = ZigbeeEndpointEnum::Light;
    } else if (name == "switch") {
        endpoint = ZigbeeEndpointEnum::Switch;
    } else if (name == "none") {
        endpoint = ZigbeeEndpointEnum::None;
    } else {
        terminalView.println("Usage: device <none|light|switch>");
        return;
    }

    const auto status = zigbeeService.getStatus();
    if (status.started && zigbeeService.getEndpoint() != endpoint) {
        terminalView.println("Endpoint applies after 'stop' + 'start'.");
    }
    zigbeeService.setEndpoint(endpoint);

    switch (endpoint) {
        case ZigbeeEndpointEnum::Light:
            terminalView.println("Tool will act as On/Off Light after 'start'.");
            break;
        case ZigbeeEndpointEnum::Switch:
            terminalView.println("Tool will act as On/Off Switch after 'start'.");
            break;
        default:
            terminalView.println("Tool will expose no endpoint.");
            break;
    }
}

/*
Handle on/off/toggle commands: control lights bound to the switch endpoint
*/
void ZigbeeController::handleOnOff(const TerminalCommand& cmd) {
    if (!ensureReadyForRadio_()) {
        return;
    }

    const std::string action = cmd.getRoot();
    bool sent = false;
    std::string confirmation;
    if (action == "on") {
        sent = zigbeeService.sendOn(true);
        confirmation = "Bound lights turned on.";
    } else if (action == "off") {
        sent = zigbeeService.sendOn(false);
        confirmation = "Bound lights turned off.";
    } else {
        sent = zigbeeService.sendToggle();
        confirmation = "Toggled bound lights.";
    }

    if (!sent) {
        terminalView.println("Failed to send command. Requires running switch endpoint with paired lights.");
        return;
    }
    terminalView.println(confirmation);
}

/*
Handle devices command: list devices bound to the current endpoint
*/
void ZigbeeController::handleDevices() {
    if (!ensureReadyForRadio_()) {
        return;
    }

    const std::vector<std::string> devices = zigbeeService.getBoundDeviceList();
    if (devices.empty()) {
        terminalView.println("No devices bound to this endpoint.");
        return;
    }

    terminalView.println(std::to_string(devices.size()) + " bound device(s):");
    for (const auto& address : devices) {
        terminalView.println("  " + address);
    }
}

/*
Handle scan command: scan [1-4], poll until done (~15s cap)
*/
void ZigbeeController::handleScan(const TerminalCommand& cmd) {
    if (!ensureReadyForRadio_()) {
        return;
    }

    int duration = 2;
    if (!cmd.getSubcommand().empty()
        && (!argTransformer.parseInt(cmd.getSubcommand(), duration) || duration < 1 || duration > 4)) {
        terminalView.println("Invalid scan duration. Usage: scan [1-4]");
        return;
    }

    if (!zigbeeService.startScan(static_cast<uint8_t>(duration))) {
        terminalView.println("Scan failed.");
        return;
    }
    terminalView.println("Scanning for networks (" + std::to_string(duration) + "s)...");

    // Poll until the scan completes (-1 = still running), at most 30 x 500ms
    int16_t status = -1;
    int polls = 0;
    while ((status = zigbeeService.getScanStatus()) == -1 && polls < 30) {
        utilityService.sleepMs(500);
        polls++;
    }
    if (status < 0) {
        terminalView.println("Scan failed.");
        return;
    }

    const auto networks = zigbeeService.takeScanResults();
    if (networks.empty()) {
        terminalView.println("No networks found.");
        return;
    }

    terminalView.println(std::to_string(networks.size()) + " network(s) found:");
    terminalView.println("PAN  CH JOIN ROUTER ED");
    for (const auto& network : networks) {
        std::ostringstream row;
        row << argTransformer.toHex(network.panId, 4) << " "
            << std::setw(2) << static_cast<int>(network.channel) << " "
            << std::left
            << std::setw(4) << (network.permitJoining ? "yes" : "no") << " "
            << std::setw(6) << (network.routerCapacity ? "yes" : "no") << " "
            << (network.endDeviceCapacity ? "yes" : "no");
        terminalView.println(row.str());
    }
}

/*
Handle reset command (factory reset network state)
*/
void ZigbeeController::handleReset() {
    if (!ensureReadyForRadio_()) {
        return;
    }
    if (!zigbeeService.factoryReset()) {
        terminalView.println("Factory reset failed.");
        return;
    }
    terminalView.println("Zigbee network state erased.");
}

/*
Handle config command
*/
void ZigbeeController::handleConfig() {
    ensureConfigured();
    printStatusLine();
}

/*
Handle help command
*/
void ZigbeeController::handleHelp() {
    terminalView.println("Zigbee commands:");
    terminalView.println("  start [coordinator|router|enddevice]  Start the stack in the given role");
    terminalView.println("  stop                                  Stop the stack");
    terminalView.println("  status                                Show network status");
    terminalView.println("  channel <11-26>                       Set primary channel (before start)");
    terminalView.println("  permit [seconds]                      Open network for joining");
    terminalView.println("  device <none|light|switch>            Select endpoint exposed after 'start'");
    terminalView.println("  on | off | toggle                     Control lights bound to the endpoint");
    terminalView.println("  devices                               List devices bound to this endpoint");
    terminalView.println("  scan [1-4]                            Scan for nearby networks");
    terminalView.println("  reset                                 Factory reset network state");
    terminalView.println("  config                                Show current configuration");
}

bool ZigbeeController::parseRole(const std::string& raw, ZigbeeRoleEnum& out) const {
    return ZigbeeRoleEnumMapper::fromString(raw, out);
}

std::string ZigbeeController::endpointToString(ZigbeeEndpointEnum endpoint) const {
    switch (endpoint) {
        case ZigbeeEndpointEnum::Light:  return "LIGHT";
        case ZigbeeEndpointEnum::Switch: return "SWITCH";
        default:                         return "NONE";
    }
}

void ZigbeeController::printStatusLine() {
    const auto status = zigbeeService.getStatus();
    std::ostringstream line;
    line << "zigbee{"
         << "supported=" << (status.supported ? "true" : "false")
         << ", started=" << (status.started ? "true" : "false")
         << ", connected=" << (status.connected ? "true" : "false")
         << ", role=" << ZigbeeRoleEnumMapper::toString(status.role)
         << ", endpoint=" << endpointToString(zigbeeService.getEndpoint())
         << ", channel=" << static_cast<int>(status.channel)
         << "}";
    terminalView.println(line.str());
}
