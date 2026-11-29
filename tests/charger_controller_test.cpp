#include "charger_controller.h"
#include <cmath>
#include <cassert>
#include <iostream>

namespace {

void testPlugInCommand() {
    evse::ChargerController controller(1);

    assert(
        controller.snapshot().state ==
        evse::ChargerState::Idle
    );

    const evse::ControllerCommand command{
        evse::CommandType::PlugIn,
        false,
        ""
    };

    const evse::ControllerResponse response =
        controller.handleCommand(command);

    assert(response.success);
    assert(response.snapshot.gunId == 1);
    assert(response.snapshot.plugged);

    assert(
        response.snapshot.state ==
        evse::ChargerState::Connected
    );

    assert(!response.completedRecord.has_value());

    assert(
        controller.snapshot().state ==
        evse::ChargerState::Connected
    );
}

void testStartChargingCommandFlow() {
    evse::ChargerController controller(2);

    const evse::ControllerCommand startCommand{
        evse::CommandType::StartCharging,
        false,
        ""
    };

    const auto startBeforePlug =
        controller.handleCommand(startCommand);

    assert(!startBeforePlug.success);

    const evse::ControllerCommand plugInCommand{
        evse::CommandType::PlugIn,
        false,
        ""
    };

    const auto plugInResponse =
        controller.handleCommand(plugInCommand);

    assert(plugInResponse.success);

    assert(
        plugInResponse.snapshot.state ==
        evse::ChargerState::Connected
    );

    const auto startBeforeReady =
        controller.handleCommand(startCommand);

    assert(!startBeforeReady.success);

    assert(
        startBeforeReady.snapshot.state ==
        evse::ChargerState::Connected
    );

    const evse::ControllerCommand readyCommand{
        evse::CommandType::SetVehicleReady,
        true,
        ""
    };

    const auto readyResponse =
        controller.handleCommand(readyCommand);

    assert(readyResponse.success);
    assert(readyResponse.snapshot.vehicleReady);

    const auto startResponse =
        controller.handleCommand(startCommand);

    assert(startResponse.success);

    assert(
        startResponse.snapshot.state ==
        evse::ChargerState::Charging
    );

    assert(startResponse.snapshot.plugged);
    assert(startResponse.snapshot.vehicleReady);
    assert(!startResponse.snapshot.sessionId.empty());
    assert(startResponse.snapshot.energyKwh == 0.0);
    assert(startResponse.snapshot.costCents == 0.0);
    assert(!startResponse.completedRecord.has_value());
}
bool nearlyEqual(double actual,
                 double expected,
                 double tolerance = 1e-9) {
    return std::abs(actual - expected) <= tolerance;
}
}
void testCompleteChargingFlow() {
    evse::ChargerController controller(3);

    const evse::ControllerCommand plugInCommand{
        evse::CommandType::PlugIn,
        false,
        ""
    };

    const evse::ControllerCommand readyCommand{
        evse::CommandType::SetVehicleReady,
        true,
        ""
    };

    const evse::ControllerCommand startCommand{
        evse::CommandType::StartCharging,
        false,
        ""
    };

    const evse::ControllerCommand stopCommand{
        evse::CommandType::StopCharging,
        false,
        ""
    };

    assert(
        controller
            .handleCommand(plugInCommand)
            .success
    );

    assert(
        controller
            .handleCommand(readyCommand)
            .success
    );

    const auto startResponse =
        controller.handleCommand(startCommand);

    assert(startResponse.success);

    const std::string sessionId =
        startResponse.snapshot.sessionId;

    assert(!sessionId.empty());

    const evse::BillingInput meterInput{
        10.0,
        220.0,
        32.0,
        80,
        20
    };

    const auto firstMeterResponse =
        controller.handleMeterData(meterInput);

    assert(firstMeterResponse.success);

    const auto secondMeterResponse =
        controller.handleMeterData(meterInput);

    assert(secondMeterResponse.success);

    const double expectedPowerKw = 7.04;
    const double expectedEnergyKwh =
        expectedPowerKw * 20.0 / 3600.0;
    const double expectedCostCents =
        expectedEnergyKwh * 100.0;

    assert(nearlyEqual(
        secondMeterResponse.snapshot.powerKw,
        expectedPowerKw
    ));

    assert(nearlyEqual(
        secondMeterResponse.snapshot.energyKwh,
        expectedEnergyKwh
    ));

    assert(nearlyEqual(
        secondMeterResponse.snapshot.costCents,
        expectedCostCents
    ));

    assert(
        !secondMeterResponse
            .completedRecord
            .has_value()
    );

    const auto stopResponse =
        controller.handleCommand(stopCommand);

    assert(stopResponse.success);

    assert(
        stopResponse.snapshot.state ==
        evse::ChargerState::Finished
    );

    assert(nearlyEqual(
        stopResponse.snapshot.powerKw,
        0.0
    ));

    assert(nearlyEqual(
        stopResponse.snapshot.energyKwh,
        expectedEnergyKwh
    ));

    assert(nearlyEqual(
        stopResponse.snapshot.costCents,
        expectedCostCents
    ));

    assert(stopResponse.completedRecord.has_value());

    const auto &record =
        stopResponse.completedRecord.value();

    assert(record.sessionId == sessionId);
    assert(record.gunId == 3);

    assert(nearlyEqual(
        record.energyKwh,
        expectedEnergyKwh
    ));

    assert(nearlyEqual(
        record.costCents,
        expectedCostCents
    ));

    const auto meterAfterStop =
        controller.handleMeterData(meterInput);

    assert(!meterAfterStop.success);

    assert(nearlyEqual(
        meterAfterStop.snapshot.energyKwh,
        expectedEnergyKwh
    ));

    assert(nearlyEqual(
        meterAfterStop.snapshot.costCents,
        expectedCostCents
    ));
}
int main() {
    testPlugInCommand();
    testStartChargingCommandFlow();
    testCompleteChargingFlow();

    std::cout << "All charger controller tests passed\n";
    return 0;
}