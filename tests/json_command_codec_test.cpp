#include "json_command_codec.h"
#include <string_view>
#include <cassert>
#include <iostream>
#include <nlohmann/json.hpp>
namespace {

void testPlugInCommand() {
    evse::JsonCommandCodec codec;

    const auto result =
        codec.decode(R"({"action":"plug_in"})");

    assert(result.success);
    assert(result.command.has_value());

    assert(
        result.command->type ==
        evse::CommandType::PlugIn
    );

    assert(!result.command->vehicleReady);
    assert(result.command->reason.empty());
}

void testEmptyCommand() {
    evse::JsonCommandCodec codec;

    const auto result = codec.decode("");

    assert(!result.success);
    assert(!result.command.has_value());
    assert(!result.message.empty());
}

void testMalformedJson() {
    evse::JsonCommandCodec codec;

    const auto result =
        codec.decode(R"({"action":)");

    assert(!result.success);
    assert(!result.command.has_value());
    assert(!result.message.empty());
}

void testJsonArray() {
    evse::JsonCommandCodec codec;

    const auto result =
        codec.decode(R"(["plug_in"])");

    assert(!result.success);
    assert(!result.command.has_value());
}

void testMissingAction() {
    evse::JsonCommandCodec codec;

    const auto result =
        codec.decode(R"({"gun_id":1})");

    assert(!result.success);
    assert(!result.command.has_value());
}

void testActionWithWrongType() {
    evse::JsonCommandCodec codec;

    const auto result =
        codec.decode(R"({"action":123})");

    assert(!result.success);
    assert(!result.command.has_value());
}

void testUnknownAction() {
    evse::JsonCommandCodec codec;

    const auto result =
        codec.decode(R"({"action":"dance"})");

    assert(!result.success);
    assert(!result.command.has_value());
}

}
void testSetVehicleReadyCommand() {
    evse::JsonCommandCodec codec;

    const auto result =
        codec.decode(
            R"({"action":"set_vehicle_ready","ready":true})"
        );

    assert(result.success);
    assert(result.command.has_value());

    assert(
        result.command->type ==
        evse::CommandType::SetVehicleReady
    );

    assert(result.command->vehicleReady);
    assert(result.command->reason.empty());
}

void testSetVehicleReadyMissingReady() {
    evse::JsonCommandCodec codec;

    const auto result =
        codec.decode(
            R"({"action":"set_vehicle_ready"})"
        );

    assert(!result.success);
    assert(!result.command.has_value());
    assert(!result.message.empty());
}

void testSetVehicleReadyWrongType() {
    evse::JsonCommandCodec codec;

    const auto result =
        codec.decode(
            R"({"action":"set_vehicle_ready","ready":"yes"})"
        );

    assert(!result.success);
    assert(!result.command.has_value());
    assert(!result.message.empty());
}
void assertDecodedAction(
    std::string_view jsonText,
    evse::CommandType expectedType
) {
    evse::JsonCommandCodec codec;

    const auto result = codec.decode(jsonText);

    assert(result.success);
    assert(result.command.has_value());
    assert(result.command->type == expectedType);
}
void testSimpleActionCommands() {
    assertDecodedAction(
        R"({"action":"start_charging"})",
        evse::CommandType::StartCharging
    );

    assertDecodedAction(
        R"({"action":"stop_charging"})",
        evse::CommandType::StopCharging
    );

    assertDecodedAction(
        R"({"action":"unplug"})",
        evse::CommandType::Unplug
    );

    assertDecodedAction(
        R"({"action":"clear_fault"})",
        evse::CommandType::ClearFault
    );
}

void testInjectFaultCommand() {
    evse::JsonCommandCodec codec;

    const auto result =
        codec.decode(
            R"({"action":"inject_fault","reason":"over current"})"
        );

    assert(result.success);
    assert(result.command.has_value());

    assert(
        result.command->type ==
        evse::CommandType::InjectFault
    );

    assert(result.command->reason == "over current");
}

void testInjectFaultMissingReason() {
    evse::JsonCommandCodec codec;

    const auto result =
        codec.decode(
            R"({"action":"inject_fault"})"
        );

    assert(!result.success);
    assert(!result.command.has_value());
}

void testInjectFaultWrongReasonType() {
    evse::JsonCommandCodec codec;

    const auto result =
        codec.decode(
            R"({"action":"inject_fault","reason":123})"
        );

    assert(!result.success);
    assert(!result.command.has_value());
}

void testInjectFaultEmptyReason() {
    evse::JsonCommandCodec codec;

    const auto result =
        codec.decode(
            R"({"action":"inject_fault","reason":""})"
        );

    assert(!result.success);
    assert(!result.command.has_value());
}

void testEncodeResponseWithoutCompletedRecord() {
    evse::JsonCommandCodec codec;

    evse::ControllerResponse response;
    response.success = true;
    response.message = "charger connected";
    response.snapshot.gunId = 1;
    response.snapshot.state =
        evse::ChargerState::Connected;
    response.snapshot.plugged = true;
    response.snapshot.vehicleReady = false;
    response.snapshot.sessionId = "";
    response.snapshot.powerKw = 0.0;
    response.snapshot.energyKwh = 0.0;
    response.snapshot.costCents = 0.0;
    response.completedRecord = std::nullopt;

    const std::string encoded =
        codec.encode(response);

    const nlohmann::json document =
        nlohmann::json::parse(encoded);

    assert(document["success"].get<bool>());
    assert(
        document["message"].get<std::string>() ==
        "charger connected"
    );

    assert(
        document["snapshot"]["gun_id"].get<int>() ==
        1
    );

    assert(
        document["snapshot"]["state"].get<std::string>() ==
        "connected"
    );

    assert(
        document["snapshot"]["plugged"].get<bool>()
    );

    assert(
        !document["snapshot"]["vehicle_ready"].get<bool>()
    );

    assert(document["completed_record"].is_null());
}

void testEncodeResponseWithCompletedRecord() {
    evse::JsonCommandCodec codec;

    evse::ControllerResponse response;
    response.success = true;
    response.message = "charging stopped";
    response.snapshot.gunId = 2;
    response.snapshot.state =
        evse::ChargerState::Finished;
    response.snapshot.plugged = true;
    response.snapshot.vehicleReady = false;
    response.snapshot.sessionId =
        "gun-2-session-1";
    response.snapshot.powerKw = 0.0;
    response.snapshot.energyKwh = 1.5;
    response.snapshot.costCents = 150.0;

    response.completedRecord =
        evse::ChargingRecord{
            "gun-2-session-1",
            2,
            1.5,
            150.0
        };

    const std::string encoded =
        codec.encode(response);

    const nlohmann::json document =
        nlohmann::json::parse(encoded);

    assert(
        document["snapshot"]["state"].get<std::string>() ==
        "finished"
    );

    assert(
        document["completed_record"]["session_id"]
            .get<std::string>() ==
        "gun-2-session-1"
    );

    assert(
        document["completed_record"]["gun_id"]
            .get<int>() ==
        2
    );

    assert(
        document["completed_record"]["energy_kwh"]
            .get<double>() ==
        1.5
    );

    assert(
        document["completed_record"]["cost_cents"]
            .get<double>() ==
        150.0
    );
}
int main() {
    testPlugInCommand();
    testEmptyCommand();
    testMalformedJson();
    testJsonArray();
    testMissingAction();
    testActionWithWrongType();
    testUnknownAction();
    testSetVehicleReadyCommand();
testSetVehicleReadyMissingReady();
testSetVehicleReadyWrongType();

testSimpleActionCommands();
testInjectFaultCommand();
testInjectFaultMissingReason();
testInjectFaultWrongReasonType();
testInjectFaultEmptyReason();

testEncodeResponseWithoutCompletedRecord();
testEncodeResponseWithCompletedRecord();
    std::cout << "All JSON command codec tests passed\n";
    return 0;
}
