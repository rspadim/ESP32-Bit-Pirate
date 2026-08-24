#include <unity.h>

#include "Controllers/ZigbeeController.h"
#include "../Inputs/FakeInput.h"
#include "../Services/FakeUtilityService.h"
#include "../Services/FakeZigbeeService.h"
#include "../Shells/FakeShell.h"
#include "../Views/FakeDeviceView.h"
#include "../Views/FakeTerminalView.h"

namespace zigbee_controller_tests {

struct ZigbeeControllerFixture {
    FakeTerminalView view;
    FakeInput input;
    FakeDeviceView device;
    FakeUtilityService utility;
    FakeZigbeeService service;
    ArgTransformer argTransformer;
    UserInputManager userInput{view, input, argTransformer};
    HelpShell helpShell{view, input, userInput};
    ZigbeeController controller{
        view,
        input,
        device,
        utility,
        service,
        argTransformer,
        userInput,
        helpShell
    };

    ZigbeeControllerFixture() {
        auto& state = GlobalState::getInstance();
        state.setCurrentMode(ModeEnum::Zigbee);
        state.setTerminalMode(TerminalTypeEnum::Standalone);
    }

    void consumeBanner() {
        view.output.clear();
        view.printCalls.clear();
        view.printlnCalls.clear();
    }
};

void test_start_without_role_defaults_to_coordinator_and_opens_network() {
    ZigbeeControllerFixture fixture;

    fixture.controller.handleCommand(TerminalCommand("start"));

    TEST_ASSERT_EQUAL_UINT32(1, fixture.service.startCalls);
    TEST_ASSERT_EQUAL_INT(static_cast<int>(ZigbeeRoleEnum::Coordinator),
                          static_cast<int>(fixture.service.startRoles[0]));
    TEST_ASSERT_EQUAL_UINT8(15, fixture.service.startChannels[0]);
    TEST_ASSERT_EQUAL_UINT32(1, fixture.service.permitCalls);
    TEST_ASSERT_EQUAL_UINT8(180, fixture.service.permitSeconds[0]);
    TEST_ASSERT_TRUE(fixture.view.contains("Starting Zigbee as COORDINATOR"));
}

void test_start_router_starts_stack_in_router_role() {
    ZigbeeControllerFixture fixture;

    fixture.controller.handleCommand(TerminalCommand("start", "router"));

    TEST_ASSERT_EQUAL_UINT32(1, fixture.service.startCalls);
    TEST_ASSERT_EQUAL_INT(static_cast<int>(ZigbeeRoleEnum::Router),
                          static_cast<int>(fixture.service.startRoles[0]));
}

void test_start_accepts_short_aliases() {
    ZigbeeControllerFixture fixture;
    fixture.controller.handleCommand(TerminalCommand("start", "zc"));
    fixture.controller.handleCommand(TerminalCommand("stop"));
    fixture.controller.handleCommand(TerminalCommand("start", "zr"));

    TEST_ASSERT_EQUAL_UINT32(2, fixture.service.startCalls);
    TEST_ASSERT_EQUAL_INT(static_cast<int>(ZigbeeRoleEnum::Coordinator),
                          static_cast<int>(fixture.service.startRoles[0]));
    TEST_ASSERT_EQUAL_INT(static_cast<int>(ZigbeeRoleEnum::Router),
                          static_cast<int>(fixture.service.startRoles[1]));
}

void test_start_with_invalid_role_reports_error_without_touching_service() {
    ZigbeeControllerFixture fixture;

    fixture.controller.handleCommand(TerminalCommand("start", "bridge"));

    TEST_ASSERT_EQUAL_UINT32(0, fixture.service.startCalls);
    TEST_ASSERT_EQUAL_UINT32(0, fixture.service.permitCalls);
    TEST_ASSERT_TRUE(fixture.view.contains("Unknown role. Usage: start [coordinator|router|enddevice]"));
}

void test_status_prints_zigbee_status_line() {
    ZigbeeControllerFixture fixture;
    fixture.service.status.started = true;
    fixture.service.status.connected = true;
    fixture.service.status.role = ZigbeeRoleEnum::Coordinator;
    fixture.service.status.channel = 15;
    fixture.service.status.panId = 0x1A2B;

    fixture.controller.handleCommand(TerminalCommand("status"));

    TEST_ASSERT_TRUE(fixture.view.contains("zigbee{"));
    TEST_ASSERT_TRUE(fixture.view.contains("supported=true"));
    TEST_ASSERT_TRUE(fixture.view.contains("started=true"));
    TEST_ASSERT_TRUE(fixture.view.contains("connected=true"));
    TEST_ASSERT_TRUE(fixture.view.contains("role=COORDINATOR"));
    TEST_ASSERT_TRUE(fixture.view.contains("channel=15}"));
}

void test_channel_within_range_is_forwarded_to_service() {
    ZigbeeControllerFixture fixture;

    fixture.controller.handleCommand(TerminalCommand("channel", "25"));

    TEST_ASSERT_EQUAL_UINT32(1, fixture.service.setChannelCalls);
    TEST_ASSERT_EQUAL_UINT8(25, fixture.service.channelsSet[0]);
    TEST_ASSERT_TRUE(fixture.view.contains("Primary channel set to 25."));
}

void test_channel_outside_range_reports_error_without_recording() {
    ZigbeeControllerFixture fixture;

    fixture.controller.handleCommand(TerminalCommand("channel", "9"));
    TEST_ASSERT_EQUAL_UINT32(0, fixture.service.setChannelCalls);
    TEST_ASSERT_TRUE(fixture.view.contains("Invalid channel. Valid range is 11..26."));

    fixture.consumeBanner();
    fixture.controller.handleCommand(TerminalCommand("channel", "27"));
    TEST_ASSERT_EQUAL_UINT32(0, fixture.service.setChannelCalls);
    TEST_ASSERT_TRUE(fixture.view.contains("Invalid channel. Valid range is 11..26."));
}

void test_channel_without_number_shows_usage() {
    ZigbeeControllerFixture fixture;

    fixture.controller.handleCommand(TerminalCommand("channel"));

    TEST_ASSERT_EQUAL_UINT32(0, fixture.service.setChannelCalls);
    TEST_ASSERT_TRUE(fixture.view.contains("Usage: channel <11-26>"));
}

void test_permit_defaults_to_60_seconds_without_arguments() {
    ZigbeeControllerFixture fixture;

    fixture.controller.handleCommand(TerminalCommand("permit"));

    TEST_ASSERT_EQUAL_UINT32(1, fixture.service.permitCalls);
    TEST_ASSERT_EQUAL_UINT8(60, fixture.service.permitSeconds[0]);
    TEST_ASSERT_TRUE(fixture.view.contains("Network open for joining devices for 60s."));
}

void test_permit_with_seconds_argument_uses_given_value() {
    ZigbeeControllerFixture fixture;

    fixture.controller.handleCommand(TerminalCommand("permit", "30"));

    TEST_ASSERT_EQUAL_UINT32(1, fixture.service.permitCalls);
    TEST_ASSERT_EQUAL_UINT8(30, fixture.service.permitSeconds[0]);
}

void test_permit_failure_reports_closed_network() {
    ZigbeeControllerFixture fixture;
    fixture.service.permitResult = false;

    fixture.controller.handleCommand(TerminalCommand("permit", "30"));

    TEST_ASSERT_TRUE(fixture.view.contains("Cannot open network"));
}

void test_stop_calls_service_stop() {
    ZigbeeControllerFixture fixture;

    fixture.controller.handleCommand(TerminalCommand("stop"));

    TEST_ASSERT_EQUAL_UINT32(1, fixture.service.stopCalls);
    TEST_ASSERT_FALSE(fixture.service.status.started);
    TEST_ASSERT_TRUE(fixture.view.contains("Zigbee stack stopped."));
}

void test_reset_calls_factory_reset_and_reports_failure() {
    ZigbeeControllerFixture fixture;

    fixture.controller.handleCommand(TerminalCommand("reset"));
    TEST_ASSERT_EQUAL_UINT32(1, fixture.service.resetCalls);
    TEST_ASSERT_TRUE(fixture.view.contains("Zigbee network state erased."));

    fixture.consumeBanner();
    fixture.service.resetResult = false;
    fixture.controller.handleCommand(TerminalCommand("reset"));
    TEST_ASSERT_EQUAL_UINT32(2, fixture.service.resetCalls);
    TEST_ASSERT_TRUE(fixture.view.contains("Factory reset failed."));
}

void test_config_prints_current_configuration() {
    ZigbeeControllerFixture fixture;

    fixture.controller.handleCommand(TerminalCommand("config"));

    TEST_ASSERT_TRUE(fixture.view.contains("zigbee{"));
}

void test_ensure_released_stops_stack_and_resets_configured_flag() {
    ZigbeeControllerFixture fixture;

    fixture.controller.ensureConfigured();
    fixture.controller.ensureReleased();
    TEST_ASSERT_EQUAL_UINT32(1, fixture.service.stopCalls);

    fixture.consumeBanner();
    fixture.controller.ensureConfigured();
    TEST_ASSERT_TRUE(fixture.view.contains("Zigbee mode. Type 'help' to list commands."));
}

void test_ensure_released_skips_stop_on_unsupported_chip_but_resets_flag() {
    ZigbeeControllerFixture fixture;
    fixture.service.supportedFlag = false;
    fixture.controller.ensureConfigured();

    fixture.controller.ensureReleased();

    TEST_ASSERT_EQUAL_UINT32(0, fixture.service.stopCalls);
}

void test_unsupported_chip_warns_and_never_reaches_service_on_start() {
    ZigbeeControllerFixture fixture;
    fixture.service.supportedFlag = false;
    fixture.service.status.supported = false;

    fixture.controller.handleCommand(TerminalCommand("start"));
    TEST_ASSERT_EQUAL_UINT32(0, fixture.service.startCalls);
    TEST_ASSERT_TRUE(fixture.view.contains("no Zigbee radio"));

    fixture.consumeBanner();
    fixture.controller.handleCommand(TerminalCommand("stop"));
    TEST_ASSERT_EQUAL_UINT32(0, fixture.service.stopCalls);

    fixture.consumeBanner();
    fixture.controller.handleCommand(TerminalCommand("status"));
    TEST_ASSERT_TRUE(fixture.view.contains("zigbee{"));
    TEST_ASSERT_TRUE(fixture.view.contains("supported=false"));
}

void test_unknown_command_displays_help() {
    ZigbeeControllerFixture fixture;

    fixture.controller.handleCommand(TerminalCommand("wat"));

    TEST_ASSERT_TRUE(fixture.view.contains("Zigbee commands:"));
    TEST_ASSERT_TRUE(fixture.view.contains("start [coordinator|router|enddevice]"));
}

void test_start_failure_reports_stack_error() {
    ZigbeeControllerFixture fixture;
    fixture.service.startResult = false;

    fixture.controller.handleCommand(TerminalCommand("start"));

    TEST_ASSERT_EQUAL_UINT32(1, fixture.service.startCalls);
    TEST_ASSERT_EQUAL_UINT32(0, fixture.service.permitCalls);
    TEST_ASSERT_TRUE(fixture.view.contains("Failed to start the Zigbee stack."));
}

void test_channel_change_while_started_hints_restart_needed() {
    ZigbeeControllerFixture fixture;
    fixture.service.status.started = true;
    fixture.service.status.channel = 15;
    fixture.controller.handleCommand(TerminalCommand("channel", "20"));

    TEST_ASSERT_EQUAL_UINT32(1, fixture.service.setChannelCalls);
    TEST_ASSERT_TRUE(fixture.view.contains("Channel applies after 'stop' + 'start'."));
}

void test_start_end_device_role_is_forwarded_to_service() {
    ZigbeeControllerFixture fixture;

    fixture.controller.handleCommand(TerminalCommand("start", "ed"));

    TEST_ASSERT_EQUAL_UINT32(1, fixture.service.startCalls);
    TEST_ASSERT_EQUAL_INT(static_cast<int>(ZigbeeRoleEnum::EndDevice),
                          static_cast<int>(fixture.service.startRoles[0]));
    TEST_ASSERT_TRUE(fixture.view.contains("Starting Zigbee as ENDDEVICE"));
    TEST_ASSERT_EQUAL_UINT32(0, fixture.service.permitCalls);
}

void test_device_light_propagates_endpoint_and_confirms() {
    ZigbeeControllerFixture fixture;

    fixture.controller.handleCommand(TerminalCommand("device", "light"));

    TEST_ASSERT_EQUAL_UINT32(1, fixture.service.setEndpointCalls);
    TEST_ASSERT_EQUAL_INT(static_cast<int>(ZigbeeEndpointEnum::Light),
                          static_cast<int>(fixture.service.endpointsSet[0]));
    TEST_ASSERT_TRUE(fixture.view.contains("Tool will act as On/Off Light after 'start'."));
}

void test_device_invalid_shows_usage_without_touching_service() {
    ZigbeeControllerFixture fixture;

    fixture.controller.handleCommand(TerminalCommand("device", "bulb"));

    TEST_ASSERT_EQUAL_UINT32(0, fixture.service.setEndpointCalls);
    TEST_ASSERT_TRUE(fixture.view.contains("Usage: device <none|light|switch>"));
}

void test_on_off_toggle_always_delegate_to_service() {
    ZigbeeControllerFixture fixture;

    fixture.controller.handleCommand(TerminalCommand("on"));
    TEST_ASSERT_EQUAL_UINT32(1, fixture.service.sendOnCalls);
    TEST_ASSERT_TRUE(fixture.service.onStates[0]);

    fixture.consumeBanner();
    fixture.controller.handleCommand(TerminalCommand("off"));
    TEST_ASSERT_EQUAL_UINT32(2, fixture.service.sendOnCalls);
    TEST_ASSERT_FALSE(fixture.service.onStates[1]);

    fixture.consumeBanner();
    fixture.controller.handleCommand(TerminalCommand("toggle"));
    TEST_ASSERT_EQUAL_UINT32(1, fixture.service.toggleCalls);
}

void test_on_failure_reports_send_error_when_service_fails() {
    ZigbeeControllerFixture fixture;
    fixture.service.sendResult = false;

    fixture.controller.handleCommand(TerminalCommand("on"));
    TEST_ASSERT_EQUAL_UINT32(1, fixture.service.sendOnCalls);
    TEST_ASSERT_TRUE(fixture.view.contains("Failed to send command"));

    fixture.consumeBanner();
    fixture.controller.handleCommand(TerminalCommand("toggle"));
    TEST_ASSERT_EQUAL_UINT32(1, fixture.service.toggleCalls);
    TEST_ASSERT_TRUE(fixture.view.contains("Failed to send command"));
}

void test_devices_with_empty_list_reports_no_devices_bound() {
    ZigbeeControllerFixture fixture;

    fixture.controller.handleCommand(TerminalCommand("devices"));

    TEST_ASSERT_EQUAL_UINT32(1, fixture.service.getBoundListCalls);
    TEST_ASSERT_TRUE(fixture.view.contains("No devices bound"));
}

void test_devices_prints_each_bound_address() {
    ZigbeeControllerFixture fixture;
    fixture.service.boundList = {"1A2B", "3C4D"};

    fixture.controller.handleCommand(TerminalCommand("devices"));

    TEST_ASSERT_EQUAL_UINT32(1, fixture.service.getBoundListCalls);
    TEST_ASSERT_TRUE(fixture.view.contains("1A2B"));
    TEST_ASSERT_TRUE(fixture.view.contains("3C4D"));
    TEST_ASSERT_FALSE(fixture.view.contains("No devices bound"));
}

void test_scan_polls_status_then_prints_table_with_pan_and_channel() {
    ZigbeeControllerFixture fixture;
    fixture.service.scanStatusQueue = {-1, -1, 3};

    ZigbeeNetworkInfo first;
    first.panId = 0x1A2B;
    first.channel = 15;
    ZigbeeNetworkInfo second;
    second.panId = 0x3C4D;
    second.channel = 20;
    fixture.service.scanResults = {first, second};

    fixture.controller.handleCommand(TerminalCommand("scan", "3"));

    TEST_ASSERT_EQUAL_UINT32(1, fixture.service.startScanCalls);
    TEST_ASSERT_EQUAL_UINT8(3, fixture.service.startScanDurations[0]);
    TEST_ASSERT_EQUAL_UINT32(3, fixture.service.getScanStatusCalls);
    TEST_ASSERT_EQUAL_UINT32(1, fixture.service.takeScanResultsCalls);
    TEST_ASSERT_TRUE(fixture.view.contains("PAN"));
    TEST_ASSERT_TRUE(fixture.view.contains("CH"));
    TEST_ASSERT_TRUE(fixture.view.contains("1A2B"));
    TEST_ASSERT_TRUE(fixture.view.contains("3C4D"));
    TEST_ASSERT_TRUE(fixture.view.contains("15"));
    TEST_ASSERT_TRUE(fixture.view.contains("20"));
}

void test_scan_without_duration_defaults_to_2_seconds() {
    ZigbeeControllerFixture fixture;
    fixture.service.scanStatusQueue = {0};

    fixture.controller.handleCommand(TerminalCommand("scan"));

    TEST_ASSERT_EQUAL_UINT32(1, fixture.service.startScanCalls);
    TEST_ASSERT_EQUAL_UINT8(2, fixture.service.startScanDurations[0]);
}

void test_scan_with_invalid_duration_shows_usage_without_starting() {
    ZigbeeControllerFixture fixture;

    fixture.controller.handleCommand(TerminalCommand("scan", "0"));
    TEST_ASSERT_EQUAL_UINT32(0, fixture.service.startScanCalls);
    TEST_ASSERT_TRUE(fixture.view.contains("Invalid scan duration. Usage: scan [1-4]"));

    fixture.consumeBanner();
    fixture.controller.handleCommand(TerminalCommand("scan", "5"));
    TEST_ASSERT_EQUAL_UINT32(0, fixture.service.startScanCalls);
    TEST_ASSERT_TRUE(fixture.view.contains("Invalid scan duration. Usage: scan [1-4]"));
}

void test_help_mentions_new_endpoint_scan_and_switch_commands() {
    ZigbeeControllerFixture fixture;

    fixture.controller.handleCommand(TerminalCommand("help"));

    TEST_ASSERT_TRUE(fixture.view.contains("Zigbee commands:"));
    TEST_ASSERT_TRUE(fixture.view.contains("device <none|light|switch>"));
    TEST_ASSERT_TRUE(fixture.view.contains("scan [1-4]"));
    TEST_ASSERT_TRUE(fixture.view.contains("on | off | toggle"));
}

}  // namespace zigbee_controller_tests

void runZigbeeControllerTests() {
    using namespace zigbee_controller_tests;
    RUN_TEST(test_start_without_role_defaults_to_coordinator_and_opens_network);
    RUN_TEST(test_start_router_starts_stack_in_router_role);
    RUN_TEST(test_start_accepts_short_aliases);
    RUN_TEST(test_start_end_device_role_is_forwarded_to_service);
    RUN_TEST(test_start_with_invalid_role_reports_error_without_touching_service);
    RUN_TEST(test_status_prints_zigbee_status_line);
    RUN_TEST(test_channel_within_range_is_forwarded_to_service);
    RUN_TEST(test_channel_outside_range_reports_error_without_recording);
    RUN_TEST(test_channel_without_number_shows_usage);
    RUN_TEST(test_permit_defaults_to_60_seconds_without_arguments);
    RUN_TEST(test_permit_with_seconds_argument_uses_given_value);
    RUN_TEST(test_permit_failure_reports_closed_network);
    RUN_TEST(test_stop_calls_service_stop);
    RUN_TEST(test_reset_calls_factory_reset_and_reports_failure);
    RUN_TEST(test_config_prints_current_configuration);
    RUN_TEST(test_ensure_released_stops_stack_and_resets_configured_flag);
    RUN_TEST(test_ensure_released_skips_stop_on_unsupported_chip_but_resets_flag);
    RUN_TEST(test_unsupported_chip_warns_and_never_reaches_service_on_start);
    RUN_TEST(test_unknown_command_displays_help);
    RUN_TEST(test_start_failure_reports_stack_error);
    RUN_TEST(test_channel_change_while_started_hints_restart_needed);
    RUN_TEST(test_device_light_propagates_endpoint_and_confirms);
    RUN_TEST(test_device_invalid_shows_usage_without_touching_service);
    RUN_TEST(test_on_off_toggle_always_delegate_to_service);
    RUN_TEST(test_on_failure_reports_send_error_when_service_fails);
    RUN_TEST(test_devices_with_empty_list_reports_no_devices_bound);
    RUN_TEST(test_devices_prints_each_bound_address);
    RUN_TEST(test_scan_polls_status_then_prints_table_with_pan_and_channel);
    RUN_TEST(test_scan_without_duration_defaults_to_2_seconds);
    RUN_TEST(test_scan_with_invalid_duration_shows_usage_without_starting);
    RUN_TEST(test_help_mentions_new_endpoint_scan_and_switch_commands);
}
