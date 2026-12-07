#pragma once
#include "charger_service.h"
#include <optional>
#include <string>
#include <mutex> // 提供std::mutex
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
    class SqliteStore;
    
    class ChargerController{
        public:
        explicit ChargerController(int gunId,SqliteStore *store = nullptr);
        ControllerResponse handleCommand(const ControllerCommand &command);
        ControllerResponse handleMeterData(const BillingInput &input);
        const ChargerSnapshot &snapshot() const noexcept;
        private:
        std::mutex mutex_; // 保护当前充电枪的业务状态
        SqliteStore *store_{nullptr};
        ControllerResponse makeResponse(const OperationResult &result) const;
        ChargerService service_;
    };
}