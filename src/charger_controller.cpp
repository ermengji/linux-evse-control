#include "charger_controller.h"
namespace evse {
    ChargerController::ChargerController(int gunId): service_(gunId){

    }

    ControllerResponse ChargerController::handleCommand(const ControllerCommand &command){
        switch (command.type){
            case CommandType::PlugIn:return makeResponse(service_.plugIn());
            case CommandType::SetVehicleReady:return makeResponse(service_.setVehicleReady(command.vehicleReady));
            case CommandType::StartCharging:return makeResponse(service_.startCharging());
            case CommandType::StopCharging:return makeResponse(service_.stopCharging());
            case CommandType::Unplug:return makeResponse(service_.unplug());
            case CommandType::InjectFault:return makeResponse(service_.injectFault(command.reason));
            case CommandType::ClearFault:return makeResponse(service_.clearFault());
        }
            return makeResponse( {false, "unknown controller command"});
}
        ControllerResponse ChargerController::handleMeterData (const BillingInput &input){
            return makeResponse(service_.recordChargingInterval(input));
        }
    
        const ChargerSnapshot & ChargerController::snapshot() const noexcept{
            return service_.snapshot();
        }
        ControllerResponse ChargerController::makeResponse (const OperationResult &result) const {
            return ControllerResponse{
                result.success,
                result.message,
                service_.snapshot(),
                service_.completedRecord()
            };
        }
    }

