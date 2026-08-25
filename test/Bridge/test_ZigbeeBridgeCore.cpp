#include <unity.h>

#include "../test/Services/FakeZigbeeService.h"
#include "../src/Bridge/ZigbeeBridgeCore.cpp"

namespace zigbee_bridge_core_tests {

// Joins the core output into one string for substring assertions
static std::string joined(const ZigbeeBridgeCore& core) {
    std::string all;
    for (const auto& line : core.output()) {
        all += line;
        all += "\n";
    }
    return all;
}

struct Fixture {
    FakeZigbeeService service;
    ZigbeeBridgeCore core{service};

    void send(const std::string& line) {
        core.handleLine(line);
    }

    bool repliedOk() {
        const auto& out = core.output();
        return !out.empty() && out.back() == "ok";
    }
};

void test_ping_answers_pong_without_touching_service() {
    Fixture f;

    f.send("ping");

    TEST_ASSERT_EQUAL_UINT32(1, f.core.output().size());
    TEST_ASSERT_EQUAL_STRING("pong", f.core.output()[0].c_str());
}

void test_unknown_command_fails() {
    Fixture f;

    f.send("wat");
    TEST_ASSERT_EQUAL_STRING("fail unknown", f.core.output().back().c_str());
}

void test_start_coordinator_forwards_role_and_channel() {
    Fixture f;

    f.send("start coordinator 15");
    TEST_ASSERT_TRUE(f.repliedOk());
    TEST_ASSERT_EQUAL_UINT32(1, f.service.startCalls);
    TEST_ASSERT_EQUAL_INT(static_cast<int>(ZigbeeRoleEnum::Coordinator),
                          static_cast<int>(f.service.startRoles[0]));
    TEST_ASSERT_EQUAL_UINT8(15, f.service.startChannels[0]);
}

void test_end_device_role_is_rejected_before_service() {
    Fixture f;

    f.send("start ed 15");

    TEST_ASSERT_EQUAL_STRING("fail role needs ED image", f.core.output().back().c_str());
    TEST_ASSERT_EQUAL_UINT32(0, f.service.startCalls);
}

void test_status_composes_wire_line_from_service_state() {
    Fixture f;
    f.service.status.supported = true;
    f.service.status.started = true;
    f.service.status.connected = true;
    f.service.status.role = ZigbeeRoleEnum::Router;
    f.service.status.channel = 20;
    f.service.status.panId = 0x1A2B;
    f.service.endpointState = ZigbeeEndpointEnum::ColorLight;

    f.send("status");

    const std::string text = joined(f.core);
    TEST_ASSERT_TRUE(text.find(
        "status{supported=1 started=1 connected=1 role=ROUTER endpoint=colorlight "
        "channel=20 panid=0x1A2B}\nok\n") != std::string::npos);
}

void test_on_off_and_toggle_forward_state_and_group() {
    Fixture f;

    f.send("on 1");
    TEST_ASSERT_TRUE(f.service.onStates[0]);
    TEST_ASSERT_EQUAL_UINT16(0, f.service.onGroups[0]);
    TEST_ASSERT_TRUE(f.repliedOk());

    f.send("on 0 0x1234");
    TEST_ASSERT_FALSE(f.service.onStates[1]);
    TEST_ASSERT_EQUAL_UINT16(0x1234, f.service.onGroups[1]);

    f.send("toggle 0xABCD");
    TEST_ASSERT_EQUAL_UINT16(0xABCD, f.service.toggleGroups[0]);

    // Group accepts plain decimal too
    f.send("toggle 4660");
    TEST_ASSERT_EQUAL_UINT16(0x1234, f.service.toggleGroups[1]);
}

void test_level_rgb_and_sensor_commands_forward_values() {
    Fixture f;

    f.send("level 128 7");
    TEST_ASSERT_EQUAL_UINT8(128, f.service.levelsSent[0]);
    TEST_ASSERT_EQUAL_UINT16(7, f.service.levelGroups[0]);

    f.send("rgb 10 20 30");
    TEST_ASSERT_EQUAL_UINT8(10, f.service.colorReds[0]);
    TEST_ASSERT_EQUAL_UINT8(30, f.service.colorBlues[0]);

    f.send("settemp -12.5");
    TEST_ASSERT_FLOAT_WITHIN(0.01, -12.5, f.service.tempValues[0]);

    f.send("sethum 55.5");
    TEST_ASSERT_FLOAT_WITHIN(0.01, 55.5, f.service.humValues[0]);

    f.send("setocc 1");
    TEST_ASSERT_TRUE(f.service.occStates[0]);

    f.send("report");
    TEST_ASSERT_EQUAL_UINT32(1, f.service.reportCalls);
    TEST_ASSERT_TRUE(f.repliedOk());
}

void test_permit_channel_and_stop_forward_to_service() {
    Fixture f;

    f.send("permit 45");
    TEST_ASSERT_EQUAL_UINT8(45, f.service.permitSeconds[0]);

    f.send("channel 22");
    TEST_ASSERT_EQUAL_UINT8(22, f.service.channelsSet[0]);

    f.send("stop");
    TEST_ASSERT_EQUAL_UINT32(1, f.service.stopCalls);
    TEST_ASSERT_TRUE(f.repliedOk());
}

void test_endpoint_names_map_both_ways() {
    Fixture f;

    struct {
        const char* wire;
        ZigbeeEndpointEnum value;
    } cases[] = {
        {"light", ZigbeeEndpointEnum::Light},
        {"dimlight", ZigbeeEndpointEnum::DimmableLight},
        {"colorlight", ZigbeeEndpointEnum::ColorLight},
        {"switch", ZigbeeEndpointEnum::Switch},
        {"tempsensor", ZigbeeEndpointEnum::TempSensor},
        {"occupancy", ZigbeeEndpointEnum::OccupancySensor},
        {"fan", ZigbeeEndpointEnum::Fan},
        {"outlet", ZigbeeEndpointEnum::Outlet},
        {"rangeextender", ZigbeeEndpointEnum::RangeExtender},
        {"none", ZigbeeEndpointEnum::None},
    };

    for (const auto& c : cases) {
        f.send(std::string("endpoint ") + c.wire);
        TEST_ASSERT_EQUAL_INT(static_cast<int>(c.value),
                              static_cast<int>(f.service.endpointsSet.back()));
        TEST_ASSERT_TRUE(f.repliedOk());
    }
}

void test_boundlist_emits_dev_lines_then_ok() {
    Fixture f;
    f.service.boundList = {"0x1111", "0x2222"};

    f.send("boundlist");

    const auto& out = f.core.output();
    TEST_ASSERT_EQUAL_UINT32(3, out.size());
    TEST_ASSERT_EQUAL_STRING("dev 0x1111", out[0].c_str());
    TEST_ASSERT_EQUAL_STRING("dev 0x2222", out[1].c_str());
    TEST_ASSERT_EQUAL_STRING("ok", out[2].c_str());
}

void test_scan_status_semantics_match_native_core() {
    Fixture f;

    // Pass-through of the service value (-2 = never started)
    f.service.scanStatusQueue = {-2};
    f.send("scanstatus");
    TEST_ASSERT_TRUE(joined(f.core).find("scanstatus -2\n") != std::string::npos);

    f.core.clearOutput();
    f.send("scanstart 2");
    TEST_ASSERT_TRUE(f.repliedOk());

    // Still running
    f.service.scanStatusQueue = {-1};
    f.core.clearOutput();
    f.send("scanstatus");
    TEST_ASSERT_TRUE(joined(f.core).find("scanstatus -1\n") != std::string::npos);

    // Completed: count reported
    f.service.scanStatusQueue = {5};
    f.core.clearOutput();
    f.send("scanstatus");
    TEST_ASSERT_TRUE(joined(f.core).find("scanstatus 5\n") != std::string::npos);
}

void test_scan_results_rows_use_bare_hex_and_flags() {
    Fixture f;
    ZigbeeNetworkInfo net;
    net.panId = 0x1A2B;
    net.channel = 15;
    net.permitJoining = true;
    net.routerCapacity = true;
    net.endDeviceCapacity = false;
    f.service.scanResults = {net};

    f.send("scanresults");

    const auto& out = f.core.output();
    TEST_ASSERT_EQUAL_STRING("net 1A2B 15 join router noed", out[0].c_str());
    TEST_ASSERT_EQUAL_STRING("ok", out[1].c_str());
}

void test_events_are_pushed_after_each_command() {
    Fixture f;
    f.service.eventLog = {"light: state=ON"};

    f.send("ping");

    const std::string text = joined(f.core);
    TEST_ASSERT_TRUE(text.find("event light: state=ON\n") != std::string::npos);
    TEST_ASSERT_TRUE(text.find("pong\n") != std::string::npos);

    // Drained: second pump adds nothing
    f.core.clearOutput();
    f.core.pumpEvents();
    TEST_ASSERT_EQUAL_UINT32(0, f.core.output().size());
}

}  // namespace zigbee_bridge_core_tests

void runZigbeeBridgeCoreTests() {
    using namespace zigbee_bridge_core_tests;
    RUN_TEST(test_ping_answers_pong_without_touching_service);
    RUN_TEST(test_unknown_command_fails);
    RUN_TEST(test_start_coordinator_forwards_role_and_channel);
    RUN_TEST(test_end_device_role_is_rejected_before_service);
    RUN_TEST(test_status_composes_wire_line_from_service_state);
    RUN_TEST(test_on_off_and_toggle_forward_state_and_group);
    RUN_TEST(test_level_rgb_and_sensor_commands_forward_values);
    RUN_TEST(test_permit_channel_and_stop_forward_to_service);
    RUN_TEST(test_endpoint_names_map_both_ways);
    RUN_TEST(test_boundlist_emits_dev_lines_then_ok);
    RUN_TEST(test_scan_status_semantics_match_native_core);
    RUN_TEST(test_scan_results_rows_use_bare_hex_and_flags);
    RUN_TEST(test_events_are_pushed_after_each_command);
}
