#pragma once
#include <string>
#include <cstdint>
#include "billing_engine.h"
#include <optional>
namespace evse{
    enum class ChargerState {
        Idle,
        Connected,
        Charging,
        Finished,
        Fault
    };
    struct OperationResult {
        bool success{false};
        std :: string message;
    };
    struct ChargerSnapshot {
        int gunId{1};
        ChargerState state{ChargerState:: Idle};
        bool plugged{false};
        bool vehicleReady{false};
        std::string fault{};
        std::string sessionId{};
        double powerKw{0.0};
        double energyKwh{0.0};
        double costCents{0.0};
    };
    struct ChargingRecord {
        std:: string sessionId;
        int gunId{0};
        double energyKwh{0.0};
        double costCents{0.0};
    };
    class ChargerService {
        public:
        explicit ChargerService(int gunId);
        OperationResult plugIn();
        OperationResult setVehicleReady(bool ready);
        OperationResult startCharging();
        OperationResult stopCharging();
        OperationResult unplug();
        OperationResult injectFault(const std::string &reason);
        OperationResult clearFault();
        const ChargerSnapshot &snapshot() const noexcept;
        OperationResult recordChargingInterval(const BillingInput &input);
        std::optional<ChargingRecord> completedRecord() const;
        private:
        ChargerSnapshot charger_;
        std::uint64_t nextSessionNumber_{1};
        BillingEngine billingEngine_;

    };

}