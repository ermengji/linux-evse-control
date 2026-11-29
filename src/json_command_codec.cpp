#include "json_command_codec.h"
#include <nlohmann/json.hpp>
namespace evse{
    std::string stateToString(ChargerState state){
        switch(state){
            case ChargerState::Idle:return "idle";
            case ChargerState::Connected:return "connected";
            case ChargerState::Charging:return "charging";
            case ChargerState::Finished:return "finished";
            case ChargerState::Fault:return "fault";
        }
        return "unkown";
    }
    CommandDecodeResult JsonCommandCodec::decode(std::string_view jsonText) const {
        if(jsonText.empty()){
            return CommandDecodeResult{false,"json command is empty",std::nullopt};
        }
        try{
            const nlohmann::json document = nlohmann::json::parse(jsonText.begin(),jsonText.end());
        
        if(!document.is_object()){
            return CommandDecodeResult{false,"json command must be an object", std::nullopt};
        }
        const auto actionIterator = document.find("action");
        if(actionIterator == document.end()){
            return CommandDecodeResult{false,"json command is missing action",std::nullopt};
        }
        if(!actionIterator->is_string()){
            return CommandDecodeResult{false,"json action must be a string", std::nullopt};
        }
        const std::string action= actionIterator->get<std::string>();
       if (action == "plug_in") { 
            return CommandDecodeResult{ 
                true,
                "command decoded", 
                ControllerCommand{ CommandType::PlugIn, false, ""  } 
            };
        } 
        if(action == "set_vehicle_ready"){
            const auto readyIterator =document.find("ready");
            if(readyIterator == document.end()){
                return CommandDecodeResult{
                     false,"set_vehicle_ready is missing ready",std::nullopt};
                }
                if(!readyIterator->is_boolean()){
                    return CommandDecodeResult{
                    false,"ready must be a boolean",std::nullopt};
            }
            const bool vehicleReady = readyIterator->get<bool>();
            return CommandDecodeResult{
                true,"command decoded",ControllerCommand{
                    CommandType::SetVehicleReady,vehicleReady,""}
            };
        }
        if(action == "start_charging"){
            return CommandDecodeResult{true,"command decoded",ControllerCommand{
                CommandType::StartCharging,false,""} };
            }
            if(action == "stop_charging"){
                return CommandDecodeResult{true,"command decoded",ControllerCommand{
                    CommandType::StopCharging,false,""} 
                };
            }
            if(action == "unplug"){
                return CommandDecodeResult{
                    true,"command decoded",ControllerCommand{
                        CommandType::Unplug,false,""}
                    };
                }
                if(action == "clear_fault"){
                    return CommandDecodeResult{
                        true,"command decoded",ControllerCommand{
                            CommandType::ClearFault,false,""}
                        };
                    }
        if(action == "inject_fault"){
            const auto reasonIterator = document.find("reason");
            if(reasonIterator  == document.end()){
                return CommandDecodeResult{false,"inject_fault is missing reason",std::nullopt};
            }
            if(!reasonIterator->is_string()){
                return CommandDecodeResult{false,"reason must be a string",std::nullopt};
            }
            const std::string reason = reasonIterator->get<std::string>();
            if(reason.empty()){
                return CommandDecodeResult{false,"reason muust be empty",std::nullopt};
            }
            return CommandDecodeResult{true,"command decoded",ControllerCommand{
                CommandType::InjectFault,false,reason}
            };
        }
        return CommandDecodeResult{false,"unkown action:" + action,std::nullopt };
    }catch(const nlohmann::json::parse_error &exception){
        return CommandDecodeResult{false,std::string (" invalid json: ")+ exception.what(),std::nullopt};
    }
        
    }

    std::string JsonCommandCodec::encode( const ControllerResponse &response) const {
        nlohmann::json document;
        document["success"] =response.success;
        document["message"] =response.message;
        document["snapshot"]["gun_id"] =response.snapshot.gunId;
        document["snapshot"]["state"] =stateToString(response.snapshot.state); 
        document["snapshot"]["plugged"] =  response.snapshot.plugged; 
        document["snapshot"]["vehicle_ready"] =  response.snapshot.vehicleReady; 
        document["snapshot"]["session_id"] =  response.snapshot.sessionId; 
        document["snapshot"]["power_kw"] = response.snapshot.powerKw; 
        document["snapshot"]["energy_kwh"] =  response.snapshot.energyKwh; 
        document["snapshot"]["cost_cents"] = response.snapshot.costCents;       
        if (response.completedRecord.has_value()) { 
        const ChargingRecord &record =  response.completedRecord.value(); 
        document["completed_record"]["session_id"] =  record.sessionId; 
        document["completed_record"]["gun_id"] =  record.gunId; 
        document["completed_record"]["energy_kwh"] =  record.energyKwh; 
        document["completed_record"]["cost_cents"] =  record.costCents; 
    } else { document["completed_record"] = nullptr; }
    return document.dump(); 
} 

}
