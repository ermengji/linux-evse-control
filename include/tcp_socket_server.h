#pragma  once
#include "command_processor.h"
#include <string>
#include <unordered_map> // 使用客户端fd到缓冲区的映射
namespace evse{

    class TcpSocketServer{
        public:
        TcpSocketServer(
        std::string address,
        int port
    );

    ~TcpSocketServer();

    TcpSocketServer(const TcpSocketServer &) = delete;
    TcpSocketServer &operator =(const TcpSocketServer &) = delete;
    void serve (CommandProcessor &processor);

    private:
    void acceptAvailableClients() ;
    void queueResponse(int clientFd, std::string response); // 将响应放入TCP客户端输出缓冲区
    bool handleClientReadable(
        int clientFd,
        CommandProcessor &processor
    );
    bool handleClientWritable(int clientFd);
    void closeClient(int clientFd);
    void updateClientEvents(int clientFd);
    std::string address_;
    std::unordered_map<int,std::string> clientInputBuffers_;
    std::unordered_map<int,std::string> clientOutputBuffers_;
    int port_{0};
    int listenFd_{-1};
    int epollFd_{-1};
};

}