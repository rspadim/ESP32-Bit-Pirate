#include <unity.h>

#include <deque>
#include <string>

#include "../src/Interfaces/IZigbeeTransport.h"
#include "../src/Services/SerialZigbeeService.cpp"

namespace serial_zigbee_service_tests {

// Byte-level fake link: responses are queued as text and consumed by the
// service through available()/read(), commands are recorded verbatim
class FakeZigbeeTransport final : public IZigbeeTransport {
public:
    bool begun = false;
    bool ended = false;
    std::vector<std::string> written;
    std::deque<char> rx;

    void pushResponse(const std::string& text) {
        for (char c : text) {
            rx.push_back(c);
        }
    }

    void begin() override { begun = true; }
    void end() override { ended = true; }
    int available() override { return static_cast<int>(rx.size()); }
    int read() override {
        if (rx.empty()) return -1;
        const char c = rx.front();
        rx.pop_front();
        return static_cast<int>(c);
    }
    void write(const std::string& data) override { written.push_back(data); }

    // Last complete command line sent by the service
    std::string lastCommand() const {
        return written.empty() ? "" : written[written.size() - 2] + written[written.size() - 1];
    }
};

struct Fixture {
    FakeZigbeeTransport transport;
    SerialZigbeeService service{transport};

    void primeLink() {
        transport.pushResponse("pong\n");
        TEST_ASSERT_TRUE(service.isSupported());
    }
};

void test_is_supported_probes_with_ping_and_caches_result() {
    Fixture f;

    TEST_ASSERT_FALSE(f.service.isSupported());
    f.transport.pushResponse("pong\n");
    TEST_ASSERT_TRUE(f.service.isSupported());
    TEST_ASSERT_TRUE(f.transport.begun);

    // Cached: no extra ping after success
    const size_t writesBefore = f.transport.written.size();
    TEST_ASSERT_TRUE(f.service.isSupported());
    TEST_ASSERT_EQUAL(writesBefore, f.transport.written.size());
}

void test_absent_module_is_reprobed_on_next_call() {
    Fixture f;

    TEST_ASSERT_FALSE(f.service.isSupported());

    // Module appears later: next probe succeeds
    f.transport.pushResponse("pong\n");
    TEST_ASSERT_TRUE(f.service.isSupported());
}

void test_is_supported_false_when_module_absent() {
    Fixture f;

    TEST_ASSERT_FALSE(f.service.isSupported());
}

void test_send_on_builds_wire_command_and_reports_ok() {
    Fixture f;
    f.primeLink();
    f.transport.pushResponse("ok\n");

    TEST_ASSERT_TRUE(f.service.sendOn(true, 0));
    TEST_ASSERT_TRUE(f.transport.lastCommand().find("on 1\n") != std::string::npos);
}

void test_group_address_is_appended_as_hex() {
    Fixture f;
    f.primeLink();
    f.transport.pushResponse("ok\n");

    TEST_ASSERT_TRUE(f.service.sendToggle(0x1234));
    TEST_ASSERT_TRUE(f.transport.lastCommand().find("toggle 0x1234\n") != std::string::npos);

    f.transport.pushResponse("ok\n");
    TEST_ASSERT_TRUE(f.service.sendColorRgb(1, 2, 3, 0xBEEF));
    TEST_ASSERT_TRUE(f.transport.lastCommand().find("rgb 1 2 3 0xBEEF\n") != std::string::npos);
}

void test_fail_response_maps_to_false() {
    Fixture f;
    f.primeLink();
    f.transport.pushResponse("fail radio\n");

    TEST_ASSERT_FALSE(f.service.sendOn(false, 0));
}

void test_channel_validation_rejects_before_writing() {
    Fixture f;
    f.primeLink();
    const size_t writesBefore = f.transport.written.size();

    TEST_ASSERT_FALSE(f.service.setChannel(30));
    TEST_ASSERT_EQUAL(writesBefore, f.transport.written.size());
}

void test_status_line_is_parsed_into_network_state() {
    Fixture f;
    f.primeLink();
    f.transport.pushResponse(
        "status{supported=1 started=1 connected=1 role=ROUTER endpoint=colorlight "
        "channel=20 panid=0x1A2B}\nok\n");

    const auto status = f.service.getStatus();
    TEST_ASSERT_TRUE(status.supported);
    TEST_ASSERT_TRUE(status.started);
    TEST_ASSERT_TRUE(status.connected);
    TEST_ASSERT_EQUAL_INT(static_cast<int>(ZigbeeRoleEnum::Router),
                          static_cast<int>(status.role));
    TEST_ASSERT_EQUAL_UINT8(20, status.channel);
    TEST_ASSERT_EQUAL_UINT16(0x1A2B, status.panId);
}

void test_endpoint_round_trip_over_the_wire() {
    Fixture f;
    f.primeLink();

    f.transport.pushResponse("ok\n");
    TEST_ASSERT_TRUE(f.service.setEndpoint(ZigbeeEndpointEnum::TempSensor));

    f.transport.pushResponse("endpoint tempsensor\nok\n");
    TEST_ASSERT_EQUAL_INT(static_cast<int>(ZigbeeEndpointEnum::TempSensor),
                          static_cast<int>(f.service.getEndpoint()));
}

void test_bound_device_list_parses_dev_lines() {
    Fixture f;
    f.primeLink();
    f.transport.pushResponse("dev 0x1234\ndev 0xABCD\nok\n");

    const auto devices = f.service.getBoundDeviceList();
    TEST_ASSERT_EQUAL_UINT32(2, devices.size());
    TEST_ASSERT_EQUAL_STRING("0x1234", devices[0].c_str());
    TEST_ASSERT_EQUAL_STRING("0xABCD", devices[1].c_str());
}

void test_scan_lifecycle_matches_native_semantics() {
    Fixture f;
    f.primeLink();

    // No scan started yet
    TEST_ASSERT_EQUAL_INT16(-2, f.service.getScanStatus());

    f.transport.pushResponse("ok\n");
    TEST_ASSERT_TRUE(f.service.startScan(2));

    f.transport.pushResponse("scanstatus -1\nok\n");
    TEST_ASSERT_EQUAL_INT16(-1, f.service.getScanStatus());

    f.transport.pushResponse("scanstatus 3\nok\n");
    TEST_ASSERT_EQUAL_INT16(3, f.service.getScanStatus());

    // Completed: back to the not-started state
    TEST_ASSERT_EQUAL_INT16(-2, f.service.getScanStatus());

    f.transport.pushResponse(
        "net 1A2B 15 join router ed\nnet 3C4D 20 nojoin norouter noed\nok\n");
    const auto networks = f.service.takeScanResults();
    TEST_ASSERT_EQUAL_UINT32(2, networks.size());
    TEST_ASSERT_EQUAL_UINT16(0x1A2B, networks[0].panId);
    TEST_ASSERT_EQUAL_UINT8(15, networks[0].channel);
    TEST_ASSERT_TRUE(networks[0].permitJoining);
    TEST_ASSERT_TRUE(networks[0].routerCapacity);
    TEST_ASSERT_TRUE(networks[0].endDeviceCapacity);
    TEST_ASSERT_FALSE(networks[1].permitJoining);
    TEST_ASSERT_FALSE(networks[1].routerCapacity);
    TEST_ASSERT_FALSE(networks[1].endDeviceCapacity);
}

void test_async_events_are_buffered_and_drained_once() {
    Fixture f;
    f.primeLink();
    f.transport.pushResponse("event light: state=ON\nstatus{started=0 connected=0 role=COORDINATOR endpoint=none channel=15 panid=0x0000}\nok\n");

    const auto status = f.service.getStatus();
    TEST_ASSERT_TRUE(status.supported);

    const auto events = f.service.takeEvents();
    TEST_ASSERT_EQUAL_UINT32(1, events.size());
    TEST_ASSERT_EQUAL_STRING("light: state=ON", events[0].c_str());

    TEST_ASSERT_TRUE(f.service.takeEvents().empty());
}

void test_silence_mid_transaction_forces_reprobe() {
    Fixture f;
    f.primeLink();

    // No response queued: transaction times out, link marked unchecked
    TEST_ASSERT_FALSE(f.service.sendOn(true, 0));
    f.transport.pushResponse("pong\n");
    TEST_ASSERT_TRUE(f.service.isSupported());
}

}  // namespace serial_zigbee_service_tests

void runSerialZigbeeServiceTests() {
    using namespace serial_zigbee_service_tests;
    RUN_TEST(test_is_supported_probes_with_ping_and_caches_result);
    RUN_TEST(test_absent_module_is_reprobed_on_next_call);
    RUN_TEST(test_is_supported_false_when_module_absent);
    RUN_TEST(test_send_on_builds_wire_command_and_reports_ok);
    RUN_TEST(test_group_address_is_appended_as_hex);
    RUN_TEST(test_fail_response_maps_to_false);
    RUN_TEST(test_channel_validation_rejects_before_writing);
    RUN_TEST(test_status_line_is_parsed_into_network_state);
    RUN_TEST(test_endpoint_round_trip_over_the_wire);
    RUN_TEST(test_bound_device_list_parses_dev_lines);
    RUN_TEST(test_scan_lifecycle_matches_native_semantics);
    RUN_TEST(test_async_events_are_buffered_and_drained_once);
    RUN_TEST(test_silence_mid_transaction_forces_reprobe);
}
