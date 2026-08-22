#include "ZigbeeController.h"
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
Handle start command: start [coordinator|router]
*/
void ZigbeeController::handleStart(const TerminalCommand& cmd) {
    if (!ensureReadyForRadio_()) {
        return;
    }

    const std::string roleRaw = argTransformer.toLower(cmd.getSubcommand());
    ZigbeeRoleEnum role = ZigbeeRoleEnum::Coordinator;
    if (!roleRaw.empty() && !parseRole(roleRaw, role)) {
        terminalView.println("Unknown role. Usage: start [coordinator|router]");
        return;
    }

    const uint8_t channel = zigbeeService.getStatus().channel;
    terminalView.print("Starting Zigbee as " + ZigbeeRoleEnumMapper::toString(role));
    terminalView.println(" on channel " + std::to_string(channel) + "...");

    if (!zigbeeService.start(role, channel)) {
        terminalView.println("Failed to start the Zigbee stack.");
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
    terminalView.println("  start [coordinator|router]  Start the stack in the given role");
    terminalView.println("  stop                        Stop the stack");
    terminalView.println("  status                      Show network status");
    terminalView.println("  channel <11-26>             Set primary channel (before start)");
    terminalView.println("  permit [seconds]            Open network for joining");
    terminalView.println("  reset                       Factory reset network state");
    terminalView.println("  config                      Show current configuration");
}

bool ZigbeeController::parseRole(const std::string& raw, ZigbeeRoleEnum& out) const {
    return ZigbeeRoleEnumMapper::fromString(raw, out);
}

void ZigbeeController::printStatusLine() {
    const auto status = zigbeeService.getStatus();
    std::ostringstream line;
    line << "zigbee{"
         << "supported=" << (status.supported ? "true" : "false")
         << ", started=" << (status.started ? "true" : "false")
         << ", connected=" << (status.connected ? "true" : "false")
         << ", role=" << ZigbeeRoleEnumMapper::toString(status.role)
         << ", channel=" << static_cast<int>(status.channel)
         << "}";
    terminalView.println(line.str());
}
