#pragma once
#include "charger_service.h"
#include <optional>
#include <string>
namespace evse{
    enum class CommandType {
        PlugIn,
        SetVehicleReady,
        StartCharging,
        StopCharging,
        Unplug,
        InjectFault,
        ClearFault
    };
    struct ControllerCommand {
        CommandType type {CommandType::PlugIn};
        bool vehicleReady{false};
        std::string reason;
    };
    struct ControllerResponse{
        bool success{false};
        std::string message;
        ChargerSnapshot snapshot;
        std::optional<ChargingRecord> completedRecord;
    };
    class ChargerController{
        public:
        explicit ChargerController(int gunId);
        ControllerResponse handleCommand(const ControllerCommand &command);
        ControllerResponse handleMeterData(const BillingInput &input);
        const ChargerSnapshot &snapshot() const noexcept;
        private:
        ControllerResponse makeResponse(const OperationResult &result) const;
        ChargerService service_;
    };
}