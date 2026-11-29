#include "charger_service.h"
#include <stdexcept>
namespace evse {
    ChargerService::ChargerService(int gunId) : charger_{gunId}{
        if (gunId <= 0){
            throw std::invalid_argument(
                "gun id must be positive"
            );
        }
    }
    OperationResult ChargerService::plugIn(){
        if(charger_.state == ChargerState::Fault){
            return {false,"cannot plug in while charger is faulty" };
        }
        if(charger_.plugged){
            return {false,"charge is already plugged in"};}
            charger_.plugged = true;
            charger_.vehicleReady =false;
            charger_.state = ChargerState::Connected;
            return{true,"charger connected"};
    }

    OperationResult ChargerService::setVehicleReady(bool ready){
        if(!charger_.plugged){
            return {false,"vehicle cannot be ready before plug-in"};
        }
        if(charger_.state == ChargerState::Fault){
            return{false,"vehicle readiness cannot change during fault"};
        }
        charger_.vehicleReady =ready;
        return{true,ready ? "vehicle is ready" : "vechic is not ready"};
    }

    OperationResult ChargerService::startCharging(){
        if(charger_.state == ChargerState::Fault){
            return {false,"cannot start charging during fault"};
        }
        if(!charger_.plugged){
            return {false,"cannot start charging before plug-in"};
        }
        if(charger_.state != ChargerState::Connected){
            return {false,"charger is not in connectede state"};
        }
        if(!charger_.vehicleReady){
            return{false,"vechcle is not ready"};
        }
        charger_.sessionId="gun-" + std::to_string(charger_.gunId) + "-session-" + std::to_string(nextSessionNumber_);
        ++nextSessionNumber_;
        charger_.powerKw = 0.0;
        charger_.energyKwh =0.0;
        charger_.costCents = 0.0;
        charger_.state = ChargerState::Charging;
        return {true,"charging started"}; 
    }

    OperationResult  ChargerService::stopCharging(){
        if(charger_.state != ChargerState::Charging){
            return {false,"vechic is not charging"};
        }
        if(charger_.sessionId.empty()){
            return {false,"lack seessionid"};
        }
        charger_.state=ChargerState::Finished;
        charger_.vehicleReady =false;
        charger_.powerKw =0.0;
        return {true,"charging is already finished"};
    }

    OperationResult ChargerService::unplug(){
        if(!charger_.plugged){
            return {false,"charge is not plugged in"};
        }
        if(charger_.state==ChargerState::Connected){
            charger_.plugged =false;
            charger_.vehicleReady=false;
            charger_.state=ChargerState::Idle;
            return {true,"charger unplugged"};
        }
        if(charger_.state == ChargerState::Charging){
            charger_.plugged=false;
            charger_.vehicleReady =false;
            charger_.state=ChargerState::Finished;
            return{true,"charging stopped because charger was unplagged"};
        }
        if(charger_.state ==ChargerState::Finished){
            charger_.plugged=false;
            charger_.vehicleReady=false;
            charger_.state=ChargerState::Idle;
            charger_.sessionId.clear();
            return {true,"charger unplugged"};

        }
        if(charger_.state==ChargerState::Fault){
            charger_.plugged =false;
            charger_.vehicleReady=false;
            charger_.state=ChargerState::Fault;
            return {true,"charger unplugged"};

        }
    }
OperationResult ChargerService::injectFault(const std::string &reason) {
    if (reason.empty()) {
        return {false, "fault reason cannot be empty"};
    }

    if (charger_.state == ChargerState::Fault) {
        return {false, "charger is already in fault state"};
    }

    charger_.fault = reason;
    charger_.vehicleReady = false;
    charger_.state = ChargerState::Fault;

    return {true, "fault injected"};
}

OperationResult ChargerService::clearFault() {
    if (charger_.state != ChargerState::Fault) {
        return {false, "charger is not in fault state"};
    }

    charger_.fault.clear();
    charger_.vehicleReady = false;

    if (!charger_.sessionId.empty()) {
        charger_.state = ChargerState::Finished;
    } else if (charger_.plugged) {
        charger_.state = ChargerState::Connected;
    } else {
        charger_.state = ChargerState::Idle;
    }

    return {true, "fault cleared"};
}
   OperationResult ChargerService::recordChargingInterval(const BillingInput &input){
    if(charger_.state != ChargerState::Charging){
        return {false,"chager is not charging"};
    }
    try{
        const BillingDelta delta = billingEngine_.calculate(input);
        charger_.powerKw = delta.powerKw;
        charger_.energyKwh += delta.energyKwh;
        charger_.costCents += delta.costCents;
        return {true,"charging interval recorded"};
    }catch(const std::invalid_argument &exception){
        return {false,exception.what()};
    }

   }
    std::optional<ChargingRecord> ChargerService::completedRecord() const{
        if(charger_.state != ChargerState::Finished){
            return std:: nullopt;
        }
        if(charger_.sessionId.empty()){
            return std :: nullopt;
        }
        return ChargingRecord{
            charger_.sessionId,
            charger_.gunId,
            charger_.energyKwh,
            charger_.costCents
        };
    }

    const ChargerSnapshot & ChargerService::snapshot() const noexcept {
        return charger_;
    }

}
