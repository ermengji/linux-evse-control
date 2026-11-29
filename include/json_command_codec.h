#pragma once
#include "charger_controller.h"
#include <optional>
#include <string>
#include <string_view>
namespace evse{
    struct CommandDecodeResult {
        bool success{false};
        std::string message;
        std::optional<ControllerCommand> command;
        
    };
    class JsonCommandCodec {
        public:
        CommandDecodeResult decode(std::string_view jsonText) const;
        std::string encode(const ControllerResponse &response) const;
    };
}