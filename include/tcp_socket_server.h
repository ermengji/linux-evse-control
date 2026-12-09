#pragma once
#include "command_processor.h"
#include <string>
#include <unordered_map>
#include <mutex>         // 提供std::mutex
#include <queue>         // 提供std::queue
#include <string>        // 提供std::string
#include "thread_pool.h" // 引入线程池
#include <csignal>
#include <sys/types.h>
namespace evse
{

    struct CompletedTask
    {                         // 保存worker完成的业务结果
        int clientFd;         // 响应所属的TCP客户端fd
        std::string response; // worker生成的JSON响应
    };

    class TcpSocketServer
    {
    public:
        TcpSocketServer(
            std::string address,
            int port);

        ~TcpSocketServer();

        TcpSocketServer(const TcpSocketServer &) = delete;
        TcpSocketServer &operator=(const TcpSocketServer &) = delete;
        void serve(CommandProcessor &processor);

    private:
        struct CompletedTask
        {
            int clientFd;
            std::string response;
        };
        std::queue<CompletedTask> completedTasks_;
        std::mutex completedTasksMutex_;
        int completionEventFd_{-1};
        ThreadPool workerPool_{2}; // 创建两个工作线程
        static constexpr std::size_t maxClientInputBytes_ = 64 * 1024;
        static constexpr std::size_t maxClientOutputBytes_ = 256 * 1024;
        void acceptAvailableClients();
        void queueResponse(int clientFd, std::string response); // 将响应放入TCP客户端输出缓冲区
        bool handleClientReadable(
            int clientFd,
            CommandProcessor &processor);
        bool handleClientWritable(int clientFd);
        void closeClient(int clientFd);
        void updateClientEvents(int clientFd);
        std::string address_;
        std::unordered_map<int, std::string> clientInputBuffers_;
        std::unordered_map<int, std::string> clientOutputBuffers_;
        int signalFd_{-1};
        int port_{0};
        int listenFd_{-1};
        int epollFd_{-1};
    };

}