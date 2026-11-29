#pragma once
#include <string>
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
    };
    class ChargerService {
        public:
        explicit ChargerService(int gunId);
        OperationResult plugIn();
        const ChargerSnapshot &snapshot() const noexcept;
        private:
        ChargerSnapshot charger_;

    };

}