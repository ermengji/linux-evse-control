#include "command_processor.h"
#include <optional>
#include "sqlite_store.h"
namespace evse{
    CommandProcessor::CommandProcessor(
        int gunId,
        SqliteStore *store
    )
    : controller_(gunId,store){
        
    }

    std::string CommandProcessor::process(std::string_view requestText){
        const CommandDecodeResult decoded = codec_.decode(requestText);
        if(!decoded.success){
            const ControllerResponse errorResponse{
                false,decoded.message,controller_.snapshot(),std::nullopt
            };
            return codec_.encode(errorResponse);
        }
        if(!decoded.command.has_value()){
            const ControllerResponse errorResponse{ false,"decoded command is missing",controller_.snapshot(),std::nullopt
        };
        return codec_.encode(errorResponse);
    }
    const  ControllerResponse response = controller_.handleCommand(decoded.command.value());
    return codec_.encode(response);
    }
    const ChargerSnapshot &CommandProcessor :: snapshot() const noexcept {
        return controller_.snapshot();
    }
}