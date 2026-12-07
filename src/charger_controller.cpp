 #include "charger_controller.h"

#include <exception>
#include <mutex>
#include <optional>
#include <string>

#include "sqlite_store.h"

namespace evse {

ChargerController::ChargerController(
    int gunId,
    SqliteStore *store
)
    : store_(store),
      service_(gunId) {
}

ControllerResponse ChargerController::handleCommand(
    const ControllerCommand &command
) {
    std::lock_guard<std::mutex> lock(mutex_);

    switch (command.type) {
        case CommandType::PlugIn:
            return makeResponse(service_.plugIn());

        case CommandType::SetVehicleReady:
            return makeResponse(
                service_.setVehicleReady(command.vehicleReady)
            );

        case CommandType::StartCharging:
            return makeResponse(service_.startCharging());

        case CommandType::StopCharging: {
            const OperationResult stopResult =
                service_.stopCharging();

            if (!stopResult.success) {
                return makeResponse(stopResult);
            }

            if (store_ == nullptr) {
                return makeResponse(stopResult);
            }

            const std::optional<ChargingRecord> completedRecord =
                service_.completedRecord();

            if (!completedRecord.has_value()) {
                const OperationResult missingRecordResult{
                    false,
                    "charging stopped but completed record is missing"
                };

                return makeResponse(missingRecordResult);
            }

            try {
                store_->saveChargingRecord(*completedRecord);
            } catch (const std::exception &exception) {
                const OperationResult persistenceFailure{
                    false,
                    std::string("persist completed record failed: ") +
                        exception.what()
                };

                return makeResponse(persistenceFailure);
            }

            return makeResponse(stopResult);
        }

        case CommandType::Unplug:
            return makeResponse(service_.unplug());

        case CommandType::InjectFault:
            return makeResponse(
                service_.injectFault(command.reason)
            );

        case CommandType::ClearFault:
            return makeResponse(service_.clearFault());
    }

    const OperationResult unknownCommandResult{
        false,
        "unknown controller command"
    };

    return makeResponse(unknownCommandResult);
}

ControllerResponse ChargerController::handleMeterData(
    const BillingInput &input
) {
    std::lock_guard<std::mutex> lock(mutex_);

    return makeResponse(
        service_.recordChargingInterval(input)
    );
}

const ChargerSnapshot &ChargerController::snapshot() const noexcept {
    return service_.snapshot();
}

ControllerResponse ChargerController::makeResponse(
    const OperationResult &result
) const {
    return ControllerResponse{
        result.success,
        result.message,
        service_.snapshot(),
        service_.completedRecord()
    };
}

}