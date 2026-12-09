#include "charger_controller.h"
#include "sqlite_store.h"

#include <cassert>
#include <filesystem>
#include <iostream>
#include <string>
#include <unistd.h>


int main() {
    const std::string databasePath =
        "/tmp/linux-evse-control-controller-" +
        std::to_string(::getpid()) +
        ".db";

    std::filesystem::remove(databasePath);

    std::string completedSessionId;

    {
        evse::SqliteStore store(databasePath);
        evse::ChargerController controller(1, &store);

        evse::ControllerCommand plugInCommand{};
        plugInCommand.type = evse::CommandType::PlugIn;

        const evse::ControllerResponse plugInResponse =
            controller.handleCommand(plugInCommand);

        assert(plugInResponse.success);
        assert(plugInResponse.snapshot.plugged);

        evse::ControllerCommand vehicleReadyCommand{};
        vehicleReadyCommand.type =
            evse::CommandType::SetVehicleReady;
        vehicleReadyCommand.vehicleReady = true;

        const evse::ControllerResponse vehicleReadyResponse =
            controller.handleCommand(vehicleReadyCommand);

        assert(vehicleReadyResponse.success);
        assert(vehicleReadyResponse.snapshot.vehicleReady);

        evse::ControllerCommand startCommand{};
        startCommand.type =
            evse::CommandType::StartCharging;

        const evse::ControllerResponse startResponse =
            controller.handleCommand(startCommand);

        assert(startResponse.success);
        assert(
            startResponse.snapshot.state ==
            evse::ChargerState::Charging
        );
        assert(!startResponse.snapshot.sessionId.empty());

        evse::ControllerCommand stopCommand{};
        stopCommand.type =
            evse::CommandType::StopCharging;

        const evse::ControllerResponse stopResponse =
            controller.handleCommand(stopCommand);

        assert(stopResponse.success);
        assert(
            stopResponse.snapshot.state ==
            evse::ChargerState::Finished
        );
        assert(stopResponse.completedRecord.has_value());

        completedSessionId =
            stopResponse.completedRecord->sessionId;

        const auto storedRecord =
            store.findChargingRecord(completedSessionId);

        assert(storedRecord.has_value());
        assert(
            storedRecord->sessionId ==
            completedSessionId
        );
        assert(storedRecord->gunId == 1);
        assert(storedRecord->energyKwh == 0.0);
        assert(storedRecord->costCents == 0.0);
    }

    {
        evse::SqliteStore reopenedStore(databasePath);

        const auto persistedRecord =
            reopenedStore.findChargingRecord(
                completedSessionId
            );

        assert(persistedRecord.has_value());
        assert(
            persistedRecord->sessionId ==
            completedSessionId
        );
        assert(persistedRecord->gunId == 1);
    }

    std::filesystem::remove(databasePath);

    std::cout
        << "controller persistence test passed\n";

    return 0;
}