#include "command_processor.h"

#include <nlohmann/json.hpp>

#include <cassert>
#include <iostream>
#include <string>

namespace {

void testPlugInRequest() {
    evse::CommandProcessor processor(1);

    const std::string responseText =
        processor.process(
            R"({"action":"plug_in"})"
        );

    const nlohmann::json response =
        nlohmann::json::parse(responseText);

    assert(response["success"].get<bool>());

    assert(
        response["snapshot"]["gun_id"].get<int>() ==
        1
    );

    assert(
        response["snapshot"]["state"].get<std::string>() ==
        "connected"
    );

    assert(
        processor.snapshot().state ==
        evse::ChargerState::Connected
    );
}

void testInvalidRequest() {
    evse::CommandProcessor processor(2);

    const std::string responseText =
        processor.process(
            R"({"action":123})"
        );

    const nlohmann::json response =
        nlohmann::json::parse(responseText);

    assert(!response["success"].get<bool>());

    assert(
        response["snapshot"]["state"].get<std::string>() ==
        "idle"
    );

    assert(
        processor.snapshot().state ==
        evse::ChargerState::Idle
    );
}

}

int main() {
    testPlugInRequest();
    testInvalidRequest();

    std::cout << "All command processor tests passed\n";
    return 0;
}