#include "unix_socket_server.h"
#include <cerrno> 
#include <cstring> 
#include <stdexcept> 
#include <utility> 
#include <array> // 使用固定大小数组作为每次read的临时缓冲区
#include <sys/socket.h> 
#include <sys/un.h> 
#include <unistd.h>
#include <fcntl.h> // 使用fcntl、F_GETFL、F_SETFL和O_NONBLOCK
#include <sys/epoll.h> // 使用epoll_create1、epoll_ctl和epoll_event
#include <csignal> // 提供SIGINT、SIGTERM和sigprocmask等信号接口
#include <sys/signalfd.h> // 提供signalfd和signalfd_siginfo

namespace evse { 

UnixSocketServer::UnixSocketServer( std::string socketPath ) :socketPath_(std::move(socketPath)) {
    if (socketPath_.empty()) { 
        throw std::invalid_argument( 
            "unix socket path must not be empty" 
        ); 
    } 

    sockaddr_un address{}; 

    if (socketPath_.size() >= sizeof(address.sun_path)) { 
        throw std::invalid_argument( 
            "unix socket path is too long" 
        ); 
    } 

    listenFd_ = ::socket( 
        AF_UNIX, // 使用Unix域Socket进行本机进程间通信
        SOCK_STREAM, // 使用可靠的字节流传输方式
        0 // 使用该地址族和类型的默认协议
    ); 

    if (listenFd_ < 0) { 
        throw std::runtime_error( 
            std::string("socket failed: ") + 
            std::strerror(errno) 
        ); 
    } 

    if (::unlink(socketPath_.c_str()) < 0 &&  errno != ENOENT) { 
        const std::string message = std::string("unlink failed: ") + std::strerror(errno);
        ::close(listenFd_); 
        listenFd_ = -1; 
        throw std::runtime_error(message); 
    } 
    address.sun_family = AF_UNIX; // 设置地址类型为Unix域Socket
    std::memcpy( 
        address.sun_path, 
        socketPath_.c_str(), 
        socketPath_.size() + 1 
    ); 

    if (::bind( 
            listenFd_, 
            reinterpret_cast<const sockaddr *>(&address), // 转换为bind要求的通用地址类型
            sizeof(address) 
        ) < 0) { 
        const std::string message = 
            std::string("bind failed: ") + 
            std::strerror(errno); 
        ::close(listenFd_); 
        listenFd_ = -1; 
        ::unlink(socketPath_.c_str()); 
        throw std::runtime_error(message); 
    } 

    if (::listen(listenFd_, 16) < 0) { 
        const std::string message = 
            std::string("listen failed: ") + 
            std::strerror(errno); 

        ::close(listenFd_); 
        listenFd_ = -1; 
        ::unlink(socketPath_.c_str()); 

        throw std::runtime_error(message); 
    } 
    epollFd_ =::epoll_create1(EPOLL_CLOEXEC);
    if(epollFd_ <0){
        const std::string message = std::string("epoll_creat1 failed: ") +std::strerror(errno);

        ::close(listenFd_);
        listenFd_ = -1;
        ::unlink(socketPath_.c_str());
        throw std::runtime_error(message);
    }
     
    epoll_event listenEvent{};
    listenEvent.events=EPOLLIN;
    listenEvent.data.fd =listenFd_;

    if(::epoll_ctl(epollFd_,EPOLL_CTL_ADD,listenFd_,&listenEvent) < 0){
        const std::string message = std::string("epoll_ctl add listen fd failed: ") + std::strerror(errno);

        ::close(epollFd_);
        epollFd_ =-1;
        ::close(listenFd_);
        listenFd_ = -1;
        ::unlink(socketPath_.c_str());

        throw std::runtime_error(message);    }
        setupSignalHandling();
} 

void UnixSocketServer::setupSignalHandling(){
    sigset_t signalMask{};
    if(::sigemptyset(&signalMask) < 0){
        const std::string message =std::string("sigemeptyset failed: ") + std::strerror(errno);
        throw std::runtime_error(message);
    }
    if(::sigaddset(&signalMask,SIGINT) < 0){
        const std::string message = std::string("sigaddset SIGINT failed: ")+ std::strerror(errno);
        throw std::runtime_error(message);
    }
    if(::sigaddset(&signalMask,SIGTERM) <0){
        const std::string message =std::string("sigaddset SIGTERM failed: ")+ std::strerror(errno);
        throw std::runtime_error(message);
    }
    if(::sigprocmask(SIG_BLOCK,&signalMask,nullptr) < 0){
        const std::string message = std::string("failed: ")+std::strerror(errno);
        throw std::runtime_error(message);
    }
    signalFd_=::signalfd(-1,&signalMask,SFD_NONBLOCK | SFD_CLOEXEC);
    if(signalFd_ <0){
        const std::string message = std::string("failed: ")+std::strerror(errno);
        throw std::runtime_error(message);
    }
    epoll_event signalEvent{};
    signalEvent.events = EPOLLIN;
    signalEvent.data.fd =signalFd_;

    const int controlResult =::epoll_ctl(
        epollFd_,
        EPOLL_CTL_ADD,
        signalFd_,
        &signalEvent
    );
    if(controlResult < 0){
        const int controlError = errno;
        ::close(signalFd_);
        signalFd_=-1;
        const std::string message=std::string("epoll_ctl add signalfd failed: ") +
            std::strerror(controlError);
            throw std::runtime_error(message);
    }
}

void UnixSocketServer::handleSignalEvent(){
    while(true){
        signalfd_siginfo signalInfo{};
        const ssize_t bytesRead =::read(
            signalFd_,&signalInfo,sizeof(signalInfo)
        );
        if(bytesRead == static_cast<ssize_t>(sizeof(signalInfo))){
            if(signalInfo.ssi_signo == SIGINT || signalInfo.ssi_signo == SIGTERM){
                running_ = false;
                return;
            }
            continue;
        }
        if(bytesRead < 0){
            const int readError = errno;
            if(readError == EINTR){
                continue;
            }
            if(readError == EAGAIN || readError ==EWOULDBLOCK){
                return;
            }
            const std::string message = std::string("read signalfd failed:")+std::strerror(errno);
            throw std::runtime_error(message);
        }
        throw std::runtime_error("short read from signalfe");
    }
}

UnixSocketServer::~UnixSocketServer() { 
    for(const auto &clientEntry : clientInPutBuffers_){
        ::close(clientEntry.first);
    }
    clientInPutBuffers_.clear();
    clientOutputBuffers_.clear();
    if(signalFd_ >= 0){
        ::close(signalFd_);
        signalFd_ =-1;
    }
    if(epollFd_ >= 0){
        ::close(epollFd_);
        epollFd_=-1;
    }

    if (listenFd_ >= 0) { 
        ::close(listenFd_); 
        listenFd_ = -1; 
    } 

    if (!socketPath_.empty()) { 
        ::unlink(socketPath_.c_str()); 
    }
} 

void UnixSocketServer::setNonBlocking(int fileDescriptor){
    const int currentFlags =::fcntl(fileDescriptor,F_GETFL,0);
    if(currentFlags <0){
        throw std::runtime_error(std::string("fcntl F_GETFL failed:") + std::strerror(errno));
    }
    if(::fcntl(fileDescriptor,F_SETFL,currentFlags|O_NONBLOCK)< 0){
        throw std::runtime_error(std::string("fctnl T_SETFL failed: ") + std::strerror(errno));
    }
}
//::fcntl(fileDescriptor, command, argument)用于控制一个已经存在的文件描述符


void UnixSocketServer::acceptAvailableClients(){
    while(true){
        const int clientFd = ::accept(listenFd_,nullptr,nullptr);
        if(clientFd >= 0){
            try{
                setNonBlocking(clientFd);
                epoll_event clientEvent{};
                clientEvent.events =EPOLLIN | EPOLLRDHUP;
                clientEvent.data.fd=clientFd;
                const int controlResult = ::epoll_ctl(epollFd_,EPOLL_CTL_ADD,clientFd,&clientEvent);
                if (controlResult < 0){
                    const std::string message = std::string("epoll_ctl add client failed: ")+std::strerror(errno);
                    throw std::runtime_error(message);
                }
                clientInPutBuffers_.emplace(clientFd,std::string{});
                clientOutputBuffers_.emplace(clientFd,std::string{});
            }catch(...){
                    ::close(clientFd);
                    throw;
                }
                continue;
        }
        const int acceptError = errno;
        if(errno == EINTR){continue;}
        if(errno == EAGAIN || errno == EWOULDBLOCK){return;}
        const std::string message =std::string("accept failed :")+std::strerror(errno);

        throw std::runtime_error(message);
    }
}

bool UnixSocketServer::handleClientReadable(int clientFd,CommandProcessor &processor){
//这里要传入processor  因为不仅要读取并恢复消息 还要把消息交给业务系统处理
    auto bufferIterator = clientInPutBuffers_.find(clientFd);
    if(bufferIterator == clientInPutBuffers_.end()){
        return false;
    }
    std::string &pending =bufferIterator->second;
    std::array<char,4096> readBuffer{};
    while(true){
        const ssize_t bytesRead = :: read(clientFd,readBuffer.data(),readBuffer.size());
        if(bytesRead >0){
            pending.append(readBuffer.data(),static_cast<std::size_t>(bytesRead));
            while(true){
                const std::size_t newlinePosition =pending.find('\n');
                if(newlinePosition == std::string::npos){break;}
                std::string requestText =pending.substr(0,newlinePosition);
                pending.erase(0,newlinePosition+1);
                if(!requestText.empty() &&requestText.back() =='\r'){
                    requestText.pop_back();
                }
                std::string responseText = processor.process(requestText);
                responseText.push_back('\n');
                queueResponse(clientFd,responseText);
            }
            continue;;
        }
        if(bytesRead == 0){
            return false;
        }
        if(errno == EINTR){
            continue;
        }
        if(errno == EAGAIN || errno == EWOULDBLOCK){
            return true;
        }
        return false;
    }
}

void UnixSocketServer::queueResponse(int clientFd,std::string response){
    auto outputIterator =clientOutputBuffers_.find(clientFd);
    if(outputIterator == clientOutputBuffers_.end()){
        throw std::runtime_error("client output buffer not found");
    }
    outputIterator->second.append(response);
    updataClientEvents(clientFd);
}

bool UnixSocketServer::handleClientWritable(int clientFd){
    auto outputIterator = clientOutputBuffers_.find(clientFd);
    if(outputIterator == clientOutputBuffers_.end()){
        return false;
    }
    std::string &outputBuffer = outputIterator->second;
        while (!outputBuffer.empty()) { 
        const ssize_t bytesWritten = ::send( 
            clientFd, 
            outputBuffer.data(), 
            outputBuffer.size(), 
            MSG_NOSIGNAL 
        );

        if (bytesWritten > 0) { // 本次成功发送了一部分或全部数据
            outputBuffer.erase( // 删除已经发送成功的数据
                0, // 从字符串开头删除
                static_cast<std::size_t>(bytesWritten) // 删除实际发送的字节数
            );

            continue; // 回到while开头，检查是否还有剩余数据
        }

        if (bytesWritten == 0) { // 没有发送任何数据
            return false; 
        }

        const int writeError = errno; // 保存send失败时的errno

        if (writeError == EINTR) { 
            continue; 
        }

        if (writeError == EAGAIN || writeError == EWOULDBLOCK) { // 发送缓冲区暂时已满
            return true; // 保留未发送数据，等待下次EPOLLOUT
        }

        return false; // 其他错误表示连接不可继续使用
    }

    updataClientEvents(clientFd); // 数据全部发送完，取消EPOLLOUT监听

    return true; // 当前客户端连接仍然正常
    }
   


void UnixSocketServer::updataClientEvents(int clientFd){
    auto outputIterator = clientOutputBuffers_.find(clientFd);
    if(outputIterator == clientOutputBuffers_.end()){
        throw std::runtime_error("client output buffer not found");
    }
    std::uint32_t interestedEvents = EPOLLIN | EPOLLRDHUP;
    if(!outputIterator->second.empty()){
        interestedEvents |= EPOLLOUT;
    }

    epoll_event clientEvent{};
    clientEvent.events = interestedEvents;
    clientEvent.data.fd = clientFd;

    const int controlResult = ::epoll_ctl(epollFd_,EPOLL_CTL_MOD,clientFd,&clientEvent);
    if(controlResult < 0){
        const std::string message = std::string("epoll_ctl modify client failed: ") + std::strerror(errno);
        throw std::runtime_error(message);
    }
}

void UnixSocketServer::closeClient(int clientFd){
    if(epollFd_>=0){
        ::epoll_ctl(epollFd_,EPOLL_CTL_DEL,clientFd,nullptr);
    }

    ::close(clientFd);
    clientInPutBuffers_.erase(clientFd);
    clientOutputBuffers_.erase(clientFd);
}

void UnixSocketServer::serve(CommandProcessor &processor){
    running_ = true;
    setNonBlocking(listenFd_);
    std::array<epoll_event,64> readyEvents{};
    while(running_){
        const int readyCount = ::epoll_wait(epollFd_,readyEvents.data(),static_cast<int>(readyEvents.size()),-1);
        if(readyCount <0){
            if(errno == EINTR){continue;}
            throw std::runtime_error(std::string("epoll_wait failed: ")+ std::strerror(errno));
        }
        for(int index =0; index < readyCount;++index){
            const epoll_event &event = readyEvents[static_cast<std::size_t>(index)];
            const int fileDescriptor = event.data.fd;
            const std::uint32_t eventFlags =event.events;
            if(fileDescriptor == signalFd_){
                if((eventFlags &(EPOLLERR | EPOLLHUP)) != 0U){
                    throw std::runtime_error("signalfd event failed");
                }
                if((eventFlags & EPOLLIN ) != 0U){
                    handleSignalEvent();
                }
                if(!running_){
                    break;
                }
                continue;
            }
            if(fileDescriptor == listenFd_){
                if((eventFlags & EPOLLIN) !=0U){

                    acceptAvailableClients();
                }
                if((eventFlags &(EPOLLERR | EPOLLHUP)) != 0U){
                    throw std::runtime_error("listeningf socket failed");
                }
                continue;
            }
            bool keepClientOpen = true;
            if((eventFlags & EPOLLIN ) != 0U){
                keepClientOpen = handleClientReadable(fileDescriptor,processor);
            }
            if(keepClientOpen && (eventFlags & EPOLLOUT) != 0U){
                keepClientOpen = handleClientWritable(fileDescriptor);
            }
            const bool connectionClosed = (eventFlags & (EPOLLERR | EPOLLHUP | EPOLLRDHUP)) != 0U;
            if(!keepClientOpen || connectionClosed) {
                closeClient(fileDescriptor);
            }
            }
    }
}
}