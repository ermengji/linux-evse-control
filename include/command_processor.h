#pragma once
#include "json_command_codec.h"
#include <string>
#include <string_view>

namespace evse{
    class CommandProcessor {
        public:
        explicit CommandProcessor(int gunId);
        std::string process(std::string_view requestText);
        const ChargerSnapshot & snapshot() const noexcept;
        private:
        JsonCommandCodec codec_;// 负责JSON请求解析和JSON响应编码
        ChargerController controller_;// 负责命令分发和业务处理
    };
}