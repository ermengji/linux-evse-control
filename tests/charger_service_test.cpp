#include "charger_service.h"

#include <cassert>
#include <iostream>
#include <stdexcept>
#include <string>
#include <cmath>

void testInitialState() {
    evse::ChargerService service(1);
    const auto &state = service.snapshot();

    assert(state.gunId == 1);
    assert(state.state == evse::ChargerState::Idle);
    assert(!state.plugged);
    assert(!state.vehicleReady);
    assert(state.fault.empty());
    assert(state.sessionId.empty());
}

void testInvalidGunId() {
    bool invalidIdRejected = false;

    try {
        evse::ChargerService invalidService(0);
        (void)invalidService;
    } catch (const std::invalid_argument &) {
        invalidIdRejected = true;
    }

    assert(invalidIdRejected);
}

void testPlugIn() {
    evse::ChargerService service(1);

    const auto result = service.plugIn();

    assert(result.success);
    assert(result.message == "charger connected");
    assert(service.snapshot().plugged);
    assert(!service.snapshot().vehicleReady);
    assert(service.snapshot().state == evse::ChargerState::Connected);

    // 重复插枪必须失败，并保持原来的Connected状态。
    const auto repeatedResult = service.plugIn();

    assert(!repeatedResult.success);
    assert(service.snapshot().plugged);
    assert(service.snapshot().state == evse::ChargerState::Connected);
}

void testVehicleReady() {
    evse::ChargerService service(1);

    // 未插枪时不能设置车辆就绪。
    const auto beforePlug = service.setVehicleReady(true);

    assert(!beforePlug.success);
    assert(!service.snapshot().vehicleReady);
    assert(service.snapshot().state == evse::ChargerState::Idle);

    assert(service.plugIn().success);

    const auto readyResult = service.setVehicleReady(true);

    assert(readyResult.success);
    assert(service.snapshot().vehicleReady);
    assert(service.snapshot().state == evse::ChargerState::Connected);

    const auto notReadyResult = service.setVehicleReady(false);

    assert(notReadyResult.success);
    assert(!service.snapshot().vehicleReady);
    assert(service.snapshot().state == evse::ChargerState::Connected);
}

void testStartCharging() {
    evse::ChargerService service(1);

    // 未插枪时不能启动。
    const auto beforePlug = service.startCharging();

    assert(!beforePlug.success);
    assert(service.snapshot().state == evse::ChargerState::Idle);
    assert(service.snapshot().sessionId.empty());

    assert(service.plugIn().success);

    // 已插枪但车辆未就绪时仍然不能启动。
    const auto beforeReady = service.startCharging();

    assert(!beforeReady.success);
    assert(service.snapshot().state == evse::ChargerState::Connected);
    assert(service.snapshot().sessionId.empty());

    assert(service.setVehicleReady(true).success);

    const auto startResult = service.startCharging();

    assert(startResult.success);
    assert(service.snapshot().state == evse::ChargerState::Charging);
    assert(service.snapshot().sessionId == "gun-1-session-1");

    const std::string firstSessionId = service.snapshot().sessionId;

    // 重复启动必须失败，且不能创建新的session。
    const auto repeatedStart = service.startCharging();

    assert(!repeatedStart.success);
    assert(service.snapshot().state == evse::ChargerState::Charging);
    assert(service.snapshot().sessionId == firstSessionId);

    // 充电过程中重复插枪也不能破坏当前状态。
    const auto repeatedPlug = service.plugIn();

    assert(!repeatedPlug.success);
    assert(service.snapshot().state == evse::ChargerState::Charging);
    assert(service.snapshot().sessionId == firstSessionId);
}

void testStopCharging() {
    evse::ChargerService service(1);

    // 尚未开始充电时不能停止。
    const auto beforeStart = service.stopCharging();

    assert(!beforeStart.success);
    assert(service.snapshot().state == evse::ChargerState::Idle);

    assert(service.plugIn().success);
    assert(service.setVehicleReady(true).success);
    assert(service.startCharging().success);

    const std::string sessionId = service.snapshot().sessionId;

    const auto stopResult = service.stopCharging();

    assert(stopResult.success);
    assert(service.snapshot().state == evse::ChargerState::Finished);
    assert(!service.snapshot().vehicleReady);

    // 暂时保留sessionId，供后续账单模块使用。
    assert(service.snapshot().sessionId == sessionId);

    // 已经结束的交易不能重复停止。
    const auto repeatedStop = service.stopCharging();

    assert(!repeatedStop.success);
    assert(service.snapshot().state == evse::ChargerState::Finished);
    assert(service.snapshot().sessionId == sessionId);
}
void testUnplugWhenIdle(){
    evse::ChargerService service(1);

    // 没有插枪时不能拔枪。
    const auto result = service.unplug();

    assert(!result.success);
    assert(service.snapshot().state == evse::ChargerState::Idle);
    assert(!service.snapshot().plugged);
    assert(service.snapshot().sessionId.empty());
}
void testUnplugFromConnected() {
    evse::ChargerService service(1);

    assert(service.plugIn().success);
    assert(service.setVehicleReady(true).success);

    const auto result = service.unplug();

    assert(result.success);
    assert(service.snapshot().state == evse::ChargerState::Idle);
    assert(!service.snapshot().plugged);
    assert(!service.snapshot().vehicleReady);
    assert(service.snapshot().sessionId.empty());
}

void testUnplugWhileCharging() {
    evse::ChargerService service(1);

    assert(service.plugIn().success);
    assert(service.setVehicleReady(true).success);
    assert(service.startCharging().success);

    const std::string sessionId = service.snapshot().sessionId;

    // 充电中拔枪必须终止充电，但暂时保留session用于后续结算。
    const auto result = service.unplug();

    assert(result.success);
    assert(service.snapshot().state == evse::ChargerState::Finished);
    assert(!service.snapshot().plugged);
    assert(!service.snapshot().vehicleReady);
    assert(service.snapshot().sessionId == sessionId);
}

void testUnplugAfterChargingFinished() {
    evse::ChargerService service(1);

    assert(service.plugIn().success);
    assert(service.setVehicleReady(true).success);
    assert(service.startCharging().success);
    assert(service.stopCharging().success);

    assert(service.snapshot().state == evse::ChargerState::Finished);
    assert(!service.snapshot().sessionId.empty());

    // 正常停止以后拔枪，回到Idle并清除已结束的session。
    const auto result = service.unplug();

    assert(result.success);
    assert(service.snapshot().state == evse::ChargerState::Idle);
    assert(!service.snapshot().plugged);
    assert(!service.snapshot().vehicleReady);
    assert(service.snapshot().sessionId.empty());
}
void testFaultValidation() {
    evse::ChargerService service(1);

    const auto emptyReason = service.injectFault("");

    assert(!emptyReason.success);
    assert(service.snapshot().state == evse::ChargerState::Idle);
    assert(service.snapshot().fault.empty());

    const auto clearWithoutFault = service.clearFault();

    assert(!clearWithoutFault.success);
    assert(service.snapshot().state == evse::ChargerState::Idle);
}
void testFaultFromIdle() {
    evse::ChargerService service(1);

    const auto faultResult = service.injectFault("emergency stop");

    assert(faultResult.success);
    assert(service.snapshot().state == evse::ChargerState::Fault);
    assert(service.snapshot().fault == "emergency stop");
    assert(!service.snapshot().plugged);
    assert(!service.snapshot().vehicleReady);
    assert(service.snapshot().sessionId.empty());

    const auto repeatedFault = service.injectFault("over temperature");

    assert(!repeatedFault.success);
    assert(service.snapshot().state == evse::ChargerState::Fault);
    assert(service.snapshot().fault == "emergency stop");

    const auto clearResult = service.clearFault();

    assert(clearResult.success);
    assert(service.snapshot().state == evse::ChargerState::Idle);
    assert(service.snapshot().fault.empty());
    assert(!service.snapshot().vehicleReady);
}

void testFaultFromConnected() {
    evse::ChargerService service(1);

    assert(service.plugIn().success);
    assert(service.setVehicleReady(true).success);

    const auto faultResult = service.injectFault("meter disconnected");

    assert(faultResult.success);
    assert(service.snapshot().state == evse::ChargerState::Fault);
    assert(service.snapshot().fault == "meter disconnected");
    assert(service.snapshot().plugged);
    assert(!service.snapshot().vehicleReady);
    assert(service.snapshot().sessionId.empty());

    const auto clearResult = service.clearFault();

    assert(clearResult.success);
    assert(service.snapshot().state == evse::ChargerState::Connected);
    assert(service.snapshot().fault.empty());
    assert(service.snapshot().plugged);
    assert(!service.snapshot().vehicleReady);
}

void testFaultWhileCharging() {
    evse::ChargerService service(1);

    assert(service.plugIn().success);
    assert(service.setVehicleReady(true).success);
    assert(service.startCharging().success);

    const std::string sessionId = service.snapshot().sessionId;

    const auto faultResult = service.injectFault("leakage detected");

    assert(faultResult.success);
    assert(service.snapshot().state == evse::ChargerState::Fault);
    assert(service.snapshot().fault == "leakage detected");
    assert(service.snapshot().plugged);
    assert(!service.snapshot().vehicleReady);
    assert(service.snapshot().sessionId == sessionId);

    const auto clearResult = service.clearFault();

    assert(clearResult.success);
    assert(service.snapshot().state == evse::ChargerState::Finished);
    assert(service.snapshot().fault.empty());
    assert(service.snapshot().plugged);
    assert(!service.snapshot().vehicleReady);
    assert(service.snapshot().sessionId == sessionId);
}
bool nearlyEqual(double actual,
                 double expected,
                 double tolerance = 1e-9) {
    return std::abs(actual - expected) <= tolerance;
}

void testChargingIntervalAccounting() {
    evse::ChargerService service(1);

    assert(service.plugIn().success);
    assert(service.setVehicleReady(true).success);
    assert(service.startCharging().success);

    const evse::BillingInput input{
        10.0,
        220.0,
        32.0,
        80,
        20
    };

    const double expectedPowerKw = 7.04;
    const double expectedEnergyKwh =
        expectedPowerKw * 10.0 / 3600.0;
    const double expectedCostCents =
        expectedEnergyKwh * 100.0;

    const auto firstResult =
        service.recordChargingInterval(input);

    assert(firstResult.success);

    const auto firstSnapshot = service.snapshot();

    assert(nearlyEqual(
        firstSnapshot.powerKw,
        expectedPowerKw
    ));

    assert(nearlyEqual(
        firstSnapshot.energyKwh,
        expectedEnergyKwh
    ));

    assert(nearlyEqual(
        firstSnapshot.costCents,
        expectedCostCents
    ));

    const auto secondResult =
        service.recordChargingInterval(input);

    assert(secondResult.success);

    const auto secondSnapshot = service.snapshot();

    assert(nearlyEqual(
        secondSnapshot.powerKw,
        expectedPowerKw
    ));

    assert(nearlyEqual(
        secondSnapshot.energyKwh,
        expectedEnergyKwh * 2.0
    ));

    assert(nearlyEqual(
        secondSnapshot.costCents,
        expectedCostCents * 2.0
    ));

    evse::BillingInput invalidInput = input;
    invalidInput.currentAmps = -1.0;

    const auto invalidResult =
        service.recordChargingInterval(invalidInput);

    assert(!invalidResult.success);

    const auto snapshotAfterInvalidInput =
        service.snapshot();

    assert(nearlyEqual(
        snapshotAfterInvalidInput.energyKwh,
        expectedEnergyKwh * 2.0
    ));

    assert(nearlyEqual(
        snapshotAfterInvalidInput.costCents,
        expectedCostCents * 2.0
    ));

    assert(service.stopCharging().success);

    const auto finishedSnapshot = service.snapshot();

    assert(
        finishedSnapshot.state ==
        evse::ChargerState::Finished
    );

    assert(nearlyEqual(
        finishedSnapshot.powerKw,
        0.0
    ));

    assert(nearlyEqual(
        finishedSnapshot.energyKwh,
        expectedEnergyKwh * 2.0
    ));

    assert(nearlyEqual(
        finishedSnapshot.costCents,
        expectedCostCents * 2.0
    ));

    const auto resultAfterStop =
        service.recordChargingInterval(input);

    assert(!resultAfterStop.success);
}
void testCompletedRecord() {
    evse::ChargerService service(2);

    const auto idleRecord = service.completedRecord();
    assert(!idleRecord.has_value());

    assert(service.plugIn().success);
    assert(service.setVehicleReady(true).success);
    assert(service.startCharging().success);

    const std::string sessionId =
        service.snapshot().sessionId;

    const auto chargingRecord =
        service.completedRecord();

    assert(!chargingRecord.has_value());

    const evse::BillingInput input{
        10.0,
        220.0,
        32.0,
        80,
        20
    };

    assert(
        service
            .recordChargingInterval(input)
            .success
    );

    assert(service.stopCharging().success);

    const auto completedRecord =
        service.completedRecord();

    assert(completedRecord.has_value());

    const double expectedPowerKw = 7.04;
    const double expectedEnergyKwh =
        expectedPowerKw * 10.0 / 3600.0;
    const double expectedCostCents =
        expectedEnergyKwh * 100.0;

    assert(completedRecord->sessionId == sessionId);
    assert(completedRecord->gunId == 2);

    assert(nearlyEqual(
        completedRecord->energyKwh,
        expectedEnergyKwh
    ));

    assert(nearlyEqual(
        completedRecord->costCents,
        expectedCostCents
    ));
}
int main() {
    testInitialState();
    testInvalidGunId();
    testPlugIn();
    testVehicleReady();
    testStartCharging();
    testStopCharging();


    testUnplugWhenIdle();
    testUnplugFromConnected();
    testUnplugWhileCharging();
    testUnplugAfterChargingFinished();

    testFaultValidation();
    testFaultFromIdle();
    testFaultFromConnected();
    testFaultWhileCharging();

    testChargingIntervalAccounting();
    testCompletedRecord();
    std::cout << "PASS: all charger service tests" << '\n';
    return 0;
}