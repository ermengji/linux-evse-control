#include "sqlite_store.h" // 提供SQLite持久化能力

#include "tcp_socket_server.h" // 提供TCP服务器

#include <exception> // 使用std::exception

#include <iostream> // 使用标准输入输出

#include <csignal>
#include <stdexcept>
#include <unistd.h>
int main() { // TCP服务器程序入口
    try { // 捕获启动和运行期间的异常
        evse::SqliteStore store("tcp-charging.db"); // 创建TCP服务器使用的数据库

        sigset_t signalMask{}; // 创建信号集合

::sigemptyset(&signalMask); // 清空信号集合

::sigaddset(&signalMask, SIGINT); // 加入Ctrl+C信号

::sigaddset(&signalMask, SIGTERM); // 加入终止信号

if (::sigprocmask(
        SIG_BLOCK,
        &signalMask,
        nullptr
    ) < 0) {
    throw std::runtime_error("block TCP signals failed");
}

        evse::CommandProcessor processor(1, &store); // 创建命令处理器并注入数据库

        evse::TcpSocketServer server( // 创建TCP服务器
            "127.0.0.1", // 只监听本机回环地址
            19090 // TCP监听端口
        );

        std::cout // 输出服务器启动信息
            << "EVSE TCP server listening on 127.0.0.1:19090"
            << std::endl;

        server.serve(processor); // 启动TCP epoll事件循环
    } catch (const std::exception &exception) { // 捕获标准异常
        std::cerr // 输出错误信息
            << "EVSE TCP server failed: "
            << exception.what()
            << std::endl;

        return 1; // 异常退出返回非零状态码
    }

    return 0; // 正常退出
}