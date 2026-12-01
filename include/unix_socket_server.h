#pragma once

#include "command_processor.h"
#include <unordered_map> // 使用哈希表保存每个客户端的接收缓冲区
#include <string>
#include <string_view>

namespace evse {

class UnixSocketServer {
public:
    explicit UnixSocketServer(std::string socketPath);

    ~UnixSocketServer();

    UnixSocketServer(const UnixSocketServer &) = delete;

    UnixSocketServer &operator=(
        const UnixSocketServer &
    ) = delete;

    void serve(CommandProcessor &processor);

private:
    bool handleClientReadable(int clientFd,CommandProcessor &processor);
    void acceptAvailableClients();
    void closeClient(int clientFd);
    void queueResponse(int clientFd,std::string response);
    bool handleClientWritable(int clientFd);
    void updataClientEvents(int clientFd);
    void setupSignalHandling();
    void handleSignalEvent();

    static void setNonBlocking(
        int fileDescriptor
    );

    int listenFd_{-1};
    int epollFd_{-1};
    int signalFd_{-1};
    bool running_{true};
    std::unordered_map<int,std::string> clientInPutBuffers_;//保存每个客户端的输入缓冲区
    std::unordered_map<int,std::string> clientOutputBuffers_;
    std::string socketPath_;
};

}