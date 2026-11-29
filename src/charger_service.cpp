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
    const ChargerSnapshot & ChargerService::snapshot() const noexcept {
        return charger_;
    }

}
