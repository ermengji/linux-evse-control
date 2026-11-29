#include "charger_service.h"
#include <cassert>
#include <iostream>
#include <stdexcept>

int main() {
    evse::ChargerService service(1);
    const auto &state = service.snapshot();
    assert(state.gunId == 1);
    assert(
        state.state == evse::ChargerState::Idle
    );
    assert(state.plugged == false);
    assert(state.vehicleReady == false);
    assert(state.fault.empty());
    assert(state.sessionId.empty());
    bool invalidIdRejected = false;
    try{
        evse::ChargerService invalidService(0);
        (void)invalidService;
    }catch (const std::invalid_argument &){
        invalidIdRejected = true;
    }
    assert(invalidIdRejected);
    const auto plugResult = service.plugIn();
    assert(plugResult.success);
    assert(plugResult.message == "charger connected");
    const auto &connectedState = service.snapshot();
    assert(connectedState.state == evse::ChargerState::Connected);
    assert(connectedState.vehicleReady == false);
    const auto repeatedPlugResult = service.plugIn();
    assert(repeatedPlugResult.success == false);
    assert(service.snapshot().state == evse::ChargerState::Connected);
    std::cout << "PASS: initial state and plug-in transition" << '\n'; // 输出全部测试通过提示
    return 0;
}