#include "tcp_socket_server.h" // 引入TCP服务器类声明

#include <arpa/inet.h>   // 提供inet_pton，将字符串IP转换成二进制地址
#include <cerrno>        // 提供errno
#include <cstring>       // 提供std::strerror
#include <fcntl.h>       // 提供fcntl和非阻塞标志
#include <netinet/in.h>  // 提供sockaddr_in和IPPROTO_TCP
#include <stdexcept>     // 提供标准异常类型
#include <sys/epoll.h>   // 提供epoll相关接口
#include <sys/socket.h>  // 提供socket、setsockopt、bind、listen
#include <unistd.h>      // 提供close
#include <array>         // 使用std::array
#include <cstdint>       // 使用std::uint32_t
#include <sys/eventfd.h> // 提供eventfd函数
#include <signal.h>
#include <sys/signalfd.h>
namespace evse
{ // 项目命名空间开始

    TcpSocketServer::TcpSocketServer( // 创建TCP监听服务器
        std::string address,          // 接收监听IP地址
        int port                      // 接收监听端口
        )
        : address_(std::move(address)), // 移动保存IP地址
          port_(port)
    { // 保存端口号
        if (address_.empty())
        {
            throw std::invalid_argument("TCP address must not be empty");
        }

        if (port_ <= 0 || port_ > 65535)
        {
            throw std::invalid_argument("TCP port must be between 1 and 65535");
        }

        listenFd_ = ::socket( // 创建TCP IPv4监听socket
            AF_INET,          // 使用IPv4地址族
            SOCK_STREAM,      // 使用面向连接的字节流
            0                 // 让系统选择默认TCP协议
        );

        if (listenFd_ < 0)
        {
            throw std::runtime_error(
                std::string("create TCP socket failed: ") +
                std::strerror(errno));
        }

        const int reuseAddress = 1; // 设置允许复用本地地址

        if (::setsockopt(            // 修改TCP监听socket选项
                listenFd_,           // 要配置的socket
                SOL_SOCKET,          // 通用socket选项层
                SO_REUSEADDR,        // 允许程序重启后快速重新绑定端口
                &reuseAddress,       // 选项值地址
                sizeof(reuseAddress) // 选项值大小
                ) < 0)
        {
            const std::string message =
                std::string("set SO_REUSEADDR failed: ") +
                std::strerror(errno);
            ::close(listenFd_);
            listenFd_ = -1;

            throw std::runtime_error(message);
        }

        sockaddr_in serverAddress{};          // 创建并清零IPv4地址结构体
        serverAddress.sin_family = AF_INET;   // 指定地址族为IPv4
        serverAddress.sin_port = ::htons(     // 将主机字节序端口转换为网络字节序
            static_cast<std::uint16_t>(port_) // 将端口转换成16位无符号整数
        );

        const int convertResult = ::inet_pton( // 将字符串IP转换成二进制IP
            AF_INET,                           // 指定输入地址为IPv4
            address_.c_str(),                  // 输入字符串地址
            &serverAddress.sin_addr            // 输出二进制地址
        );

        if (convertResult != 1)
        {
            ::close(listenFd_);
            listenFd_ = -1;

            throw std::invalid_argument("invalid TCP IPv4 address");
        }

        if (::bind(                                                 // 将socket绑定到指定IP和端口
                listenFd_,                                          // TCP监听socket
                reinterpret_cast<const sockaddr *>(&serverAddress), // 转换地址结构体指针类型
                sizeof(serverAddress)                               // 地址结构体大小
                ) < 0)
        {
            const std::string message =
                std::string("bind TCP socket failed: ") +
                std::strerror(errno);

            ::close(listenFd_);
            listenFd_ = -1;

            throw std::runtime_error(message);
        }

        if (::listen(listenFd_, SOMAXCONN) < 0)
        { // 将socket设置为监听状态
            const std::string message =
                std::string("listen TCP socket failed: ") +
                std::strerror(errno);

            ::close(listenFd_);
            listenFd_ = -1;

            throw std::runtime_error(message);
        }

        const int currentFlags = ::fcntl( // 读取监听socket当前文件状态标志
            listenFd_,                    // 要读取的socket
            F_GETFL,                      // 获取文件状态标志
            0                             // 该参数对F_GETFL无效
        );

        if (currentFlags < 0 || // 检查读取标志是否失败
            ::fcntl(listenFd_, F_SETFL, currentFlags | O_NONBLOCK) < 0)
        { // 增加非阻塞标志
            const std::string message =
                std::string("set TCP socket nonblocking failed: ") +
                std::strerror(errno);
            ::close(listenFd_);
            listenFd_ = -1;
            throw std::runtime_error(message); // 抛出非阻塞设置异常
        }

        epollFd_ = ::epoll_create1(EPOLL_CLOEXEC); // 创建epoll实例

        if (epollFd_ < 0)
        {
            const std::string message =
                std::string("create TCP epoll failed: ") +
                std::strerror(errno);

            ::close(listenFd_);
            listenFd_ = -1;

            throw std::runtime_error(message);
        }

        sigset_t signalMask{}; // 创建信号集合

        ::sigemptyset(&signalMask); // 清空信号集合

        ::sigaddset(&signalMask, SIGINT); // 监听Ctrl+C信号

        ::sigaddset(&signalMask, SIGTERM); // 监听终止信号

        if (::sigprocmask(
                SIG_BLOCK,
                &signalMask,
                nullptr) < 0)
        {
            throw std::runtime_error(
                std::string("block TCP signals failed: ") +
                std::strerror(errno));
        }

        signalFd_ = ::signalfd(
            -1,
            &signalMask,
            SFD_NONBLOCK | SFD_CLOEXEC);

        if (signalFd_ < 0)
        {
            throw std::runtime_error(
                std::string("create TCP signal fd failed: ") +
                std::strerror(errno));
        }

        completionEventFd_ = ::eventfd(0, EFD_NONBLOCK | EFD_CLOEXEC);
        if (completionEventFd_ < 0)
        {
            const std::string message =
                std::string("create completion event failed: ") +
                std::strerror(errno);
            ::close(epollFd_);
            epollFd_ = -1;
            ::close(listenFd_);
            listenFd_ = -1;
            throw std::runtime_error(message);
        }

        epoll_event signalEvent{};

        signalEvent.events = EPOLLIN;

        signalEvent.data.fd = signalFd_;

        if (::epoll_ctl(
                epollFd_,
                EPOLL_CTL_ADD,
                signalFd_,
                &signalEvent) < 0)
        {
            const std::string message =
                std::string("add TCP signal fd failed: ") +
                std::strerror(errno);

            ::close(signalFd_);
            signalFd_ = -1;

            throw std::runtime_error(message);
        }

        epoll_event completionEvent{};
        completionEvent.events = EPOLLIN;
        completionEvent.data.fd = completionEventFd_;
        if (::epoll_ctl(
                epollFd_,
                EPOLL_CTL_ADD,
                completionEventFd_,
                &completionEvent) < 0)
        {
            const std::string message =
                std::string("add completion event failed: ") +
                std::strerror(errno);
            ::close(completionEventFd_);
            completionEventFd_ = -1;
            ::close(epollFd_);
            epollFd_ = -1;
            ::close(listenFd_);
            listenFd_ = -1;
            throw std::runtime_error(message);
        }
        epoll_event listenEvent{};
        listenEvent.events = EPOLLIN;
        listenEvent.data.fd = listenFd_;

        if (::epoll_ctl(
                epollFd_,
                EPOLL_CTL_ADD,
                listenFd_,
                &listenEvent) < 0)
        {
            const std::string message =
                std::string("add TCP listen socket to epoll failed: ") +
                std::strerror(errno);

            ::close(epollFd_);
            epollFd_ = -1;

            ::close(listenFd_);
            listenFd_ = -1;

            throw std::runtime_error(message);
        }
    }

    TcpSocketServer::~TcpSocketServer()
    {
        for (const auto &clientEntry : clientInputBuffers_)
        {
            ::close(clientEntry.first);
        }

        clientInputBuffers_.clear();
        clientOutputBuffers_.clear();

        if (signalFd_ >= 0)
        {                       // 判断signal fd是否有效
            ::close(signalFd_); // 关闭signal fd
            signalFd_ = -1;     // 标记为已关闭
        }

        if (completionEventFd_ >= 0)
        {
            ::close(completionEventFd_);
            completionEventFd_ = -1;
        }

        if (epollFd_ >= 0)
        {
            ::close(epollFd_);
            epollFd_ = -1;
        }

        if (listenFd_ >= 0)
        {
            ::close(listenFd_);
            listenFd_ = -1;
        }
    }

    bool TcpSocketServer::handleClientReadable(
        int clientFd,
        CommandProcessor &processor)
    {
        auto bufferIterator = clientInputBuffers_.find(clientFd);

        if (bufferIterator == clientInputBuffers_.end())
        {
            return false;
        }

        std::string &pendingInput = bufferIterator->second;
        std::array<char, 4096> readBuffer{};

        while (true)
        {
            const ssize_t bytesRead = ::read(
                clientFd,
                readBuffer.data(),
                readBuffer.size());

            if (bytesRead > 0)
            {
                pendingInput.append(
                    readBuffer.data(),
                    static_cast<std::size_t>(bytesRead));
                if (pendingInput.size() > maxClientInputBytes_)
                {
                    return false;
                }

                while (true)
                {
                    const std::size_t newlinePosition =
                        pendingInput.find('\n');

                    if (newlinePosition == std::string::npos)
                    {
                        break;
                    }

                    std::string requestText =
                        pendingInput.substr(0, newlinePosition);

                    pendingInput.erase(
                        0,
                        newlinePosition + 1);

                    if (!requestText.empty() &&
                        requestText.back() == '\r')
                    {
                        requestText.pop_back();
                    }

                    if (requestText.empty())
                    {
                        continue;
                    }

                    workerPool_.submit(
                        [this, clientFd, requestText, &processor]
                        {
                            std::string responseText;

                            try
                            {
                                responseText = processor.process(requestText);
                            }
                            catch (const std::exception &exception)
                            {
                                responseText =
                                    std::string("{\"success\":false,\"message\":\"") +
                                    exception.what() +
                                    "\"}";
                            }
                            catch (...)
                            {
                                responseText =
                                    "{\"success\":false,\"message\":\"unknown worker error\"}";
                            }

                            responseText.push_back('\n');

                            {
                                std::lock_guard<std::mutex> lock(
                                    completedTasksMutex_);

                                completedTasks_.push(
                                    CompletedTask{
                                        clientFd,
                                        std::move(responseText)});
                            }

                            const std::uint64_t notification = 1;

                            const ssize_t bytesWritten = ::write(
                                completionEventFd_,
                                &notification,
                                sizeof(notification));

                            (void)bytesWritten;
                        });
                }

                continue;
            }

            if (bytesRead == 0)
            {
                return false;
            }

            const int readError = errno;

            if (readError == EINTR)
            {
                continue;
            }

            if (readError == EAGAIN ||
                readError == EWOULDBLOCK)
            {
                return true;
            }

            return false;
        }
    }

    bool TcpSocketServer::handleClientWritable(int clientFd)
    {
        auto outputIterator =
            clientOutputBuffers_.find(clientFd);

        if (outputIterator == clientOutputBuffers_.end())
        {
            return false;
        }

        std::string &outputBuffer =
            outputIterator->second;

        while (!outputBuffer.empty())
        {
            const ssize_t bytesWritten = ::send(
                clientFd,
                outputBuffer.data(),
                outputBuffer.size(),
                MSG_NOSIGNAL);

            if (bytesWritten > 0)
            {
                outputBuffer.erase(
                    0,
                    static_cast<std::size_t>(bytesWritten));

                continue;
            }

            if (bytesWritten == 0)
            {
                return false;
            }

            const int writeError = errno;

            if (writeError == EINTR)
            {
                continue;
            }

            if (writeError == EAGAIN ||
                writeError == EWOULDBLOCK)
            {
                return true;
            }

            return false;
        }

        updateClientEvents(clientFd);
        return true;
    }

    void TcpSocketServer::queueResponse( // 保存TCP客户端待发送的响应
        int clientFd,                    // 当前TCP客户端fd
        std::string response             // 完整JSON响应
    )
    {
        auto outputIterator =
            clientOutputBuffers_.find(clientFd); // 查找客户端输出缓冲区

        if (outputIterator == clientOutputBuffers_.end())
        {                                                                   // 客户端不存在
            throw std::runtime_error("TCP client output buffer not found"); // 抛出状态异常
        }

        if (outputIterator->second.size() + response.size() >
            maxClientOutputBytes_)
        {
            throw std::runtime_error(
                "TCP client output buffer exceeded");
        }

        outputIterator->second.append(response);

        updateClientEvents(clientFd); // 根据输出缓冲区状态更新EPOLLOUT
    }

    void TcpSocketServer::updateClientEvents(int clientFd)
    { // 更新TCP客户端的epoll关注事件
        auto outputIterator =
            clientOutputBuffers_.find(clientFd); // 查找客户端输出缓冲区

        if (outputIterator == clientOutputBuffers_.end())
        {                                                                   // 客户端不存在
            throw std::runtime_error("TCP client output buffer not found"); // 抛出状态异常
        }

        std::uint32_t interestedEvents =
            EPOLLIN | EPOLLRDHUP; // 默认关注可读和对端关闭

        if (!outputIterator->second.empty())
        {                                 // 输出缓冲区中存在待发送数据
            interestedEvents |= EPOLLOUT; // 增加可写事件监听
        }

        epoll_event clientEvent{};             // 创建并清零客户端事件结构体
        clientEvent.events = interestedEvents; // 设置需要关注的事件集合
        clientEvent.data.fd = clientFd;        // 保存事件对应的客户端fd

        const int controlResult = ::epoll_ctl( // 修改客户端的epoll配置
            epollFd_,                          // 当前epoll实例
            EPOLL_CTL_MOD,                     // 修改已经注册的客户端
            clientFd,                          // 要修改的客户端fd
            &clientEvent                       // 新的事件配置
        );

        if (controlResult < 0)
        {                                                          // 检查修改是否成功
            throw std::runtime_error(                              // 抛出epoll配置异常
                std::string("modify TCP client events failed: ") + // 添加错误位置
                std::strerror(errno)                               // 添加系统错误原因
            );
        }
    }

    void TcpSocketServer::acceptAvailableClients()
    { // 接收当前等待队列中的所有TCP客户端
        while (true)
        {                                  // 循环接收，直到连接队列暂时为空
            const int clientFd = ::accept( // 从监听socket接收一个客户端
                listenFd_,                 // TCP监听socket
                nullptr,                   // 当前不保存客户端IP地址
                nullptr                    // 当前不保存客户端地址长度
            );

            if (clientFd >= 0)
            {                                     // 非负数表示成功接收到客户端
                const int currentFlags = ::fcntl( // 读取客户端当前文件状态
                    clientFd,                     // 当前客户端fd
                    F_GETFL,                      // 获取文件状态标志
                    0                             // F_GETFL不使用该参数
                );

                if (currentFlags < 0 ||           // 读取客户端标志失败
                    ::fcntl(                      // 将客户端设置为非阻塞
                        clientFd,                 // 当前客户端fd
                        F_SETFL,                  // 修改文件状态标志
                        currentFlags | O_NONBLOCK // 保留原标志并增加非阻塞
                        ) < 0)
                {
                    ::close(clientFd);                                             // 设置失败时关闭客户端fd
                    throw std::runtime_error("set TCP client nonblocking failed"); // 抛出异常
                }

                epoll_event clientEvent{};                 // 创建并清零客户端事件配置
                clientEvent.events = EPOLLIN | EPOLLRDHUP; // 监听可读和对端关闭
                clientEvent.data.fd = clientFd;            // 保存当前客户端fd

                if (::epoll_ctl(       // 将客户端加入epoll
                        epollFd_,      // 当前epoll实例
                        EPOLL_CTL_ADD, // 添加新的客户端fd
                        clientFd,      // 要加入的客户端
                        &clientEvent   // 客户端事件配置
                        ) < 0)
                {
                    ::close(clientFd);                                          // 注册失败时关闭客户端fd
                    throw std::runtime_error("add TCP client to epoll failed"); // 抛出异常
                }

                clientInputBuffers_.emplace( // 为客户端创建输入缓冲区
                    clientFd,                // 使用客户端fd作为键
                    std::string{}            // 初始内容为空
                );

                clientOutputBuffers_.emplace( // 为客户端创建输出缓冲区
                    clientFd,                 // 使用客户端fd作为键
                    std::string{}             // 初始内容为空
                );

                continue; // 当前客户端处理完成，继续接收下一个客户端
            }

            const int acceptError = errno; // 保存accept失败时的错误码

            if (acceptError == EINTR)
            {             // accept被信号中断
                continue; // 重新尝试接收
            }

            if (acceptError == EAGAIN || // 非阻塞队列中暂时没有更多连接
                acceptError == EWOULDBLOCK)
            {
                return; // 本轮客户端已经全部接收完成
            }

            throw std::runtime_error(                // 处理真正的accept错误
                std::string("TCP accept failed: ") + // 添加错误位置
                std::strerror(acceptError)           // 添加系统错误原因
            );
        }
    }

    void TcpSocketServer::closeClient(int clientFd)
    { // 关闭并清理一个TCP客户端
        if (epollFd_ >= 0)
        {                      // 检查epoll实例是否仍然有效
            ::epoll_ctl(       // 从epoll监听集合中删除客户端
                epollFd_,      // 当前epoll实例
                EPOLL_CTL_DEL, // 删除操作
                clientFd,      // 要删除的客户端fd
                nullptr        // 删除操作不需要事件配置
            );
        }

        ::close(clientFd); // 关闭客户端文件描述符

        clientInputBuffers_.erase(clientFd); // 删除客户端输入缓冲区

        clientOutputBuffers_.erase(clientFd); // 删除客户端输出缓冲区
    }

    void TcpSocketServer::serve(CommandProcessor &processor)
    {                                              // 启动TCP服务器事件循环
        std::array<epoll_event, 64> readyEvents{}; // 保存epoll返回的就绪事件
        bool running = true;

        while (running)
        {                                             // 持续处理TCP连接和客户端事件
            const int readyCount = ::epoll_wait(      // 等待文件描述符事件
                epollFd_,                             // 当前epoll实例
                readyEvents.data(),                   // 就绪事件数组
                static_cast<int>(readyEvents.size()), // 数组最大容量
                -1                                    // 无限等待
            );

            if (readyCount < 0)
            { // epoll_wait调用失败
                if (errno == EINTR)
                {             // 被信号中断
                    continue; // 重新等待
                }

                throw std::runtime_error( // 抛出真正的epoll错误
                    std::string("TCP epoll_wait failed: ") +
                    std::strerror(errno));
            }

            for (int index = 0; index < readyCount; ++index)
            {                              // 遍历所有就绪事件
                const epoll_event &event = // 取得当前事件
                    readyEvents[static_cast<std::size_t>(index)];

                const int fileDescriptor = event.data.fd;      // 取得事件对应的fd
                const std::uint32_t eventFlags = event.events; // 取得事件标志

                if (fileDescriptor == signalFd_)
                {                                  // 判断当前事件是否来自信号fd
                    signalfd_siginfo signalInfo{}; // 保存信号信息

                    while (::read(
                               signalFd_,         // 要读取的信号fd
                               &signalInfo,       // 保存信号内容
                               sizeof(signalInfo) // 必须读取完整结构体
                               ) == sizeof(signalInfo))
                    {
                    }

                    running = false; // 通知外层循环准备退出

                    continue; // 不把signal fd当作客户端处理
                }

                if (fileDescriptor == completionEventFd_)
                {
                    std::uint64_t notificationCount = 0;

                    while (::read(
                               completionEventFd_,
                               &notificationCount,
                               sizeof(notificationCount)) > 0)
                    {
                    }

                    while (true)
                    {
                        CompletedTask completedTask{-1, {}};

                        {
                            std::lock_guard<std::mutex> lock(
                                completedTasksMutex_);

                            if (completedTasks_.empty())
                            {
                                break;
                            }

                            completedTask =
                                std::move(completedTasks_.front());

                            completedTasks_.pop();
                        }

                        if (clientOutputBuffers_.find(
                                completedTask.clientFd) == clientOutputBuffers_.end())
                        {
                            continue;
                        }

                        try
                        {
                            queueResponse(
                                completedTask.clientFd,
                                std::move(completedTask.response));
                        }
                        catch (const std::exception &)
                        {
                            closeClient(completedTask.clientFd);
                        }
                    }

                    continue;
                }

                if (fileDescriptor == listenFd_)
                { // 当前事件来自TCP监听socket
                    if ((eventFlags & (EPOLLERR | EPOLLHUP)) != 0U)
                    {                                                            // 监听socket发生错误
                        throw std::runtime_error("TCP listening socket failed"); // 终止服务器
                    }

                    if ((eventFlags & EPOLLIN) != 0U)
                    {                             // 有客户端等待连接
                        acceptAvailableClients(); // 接收并注册所有等待中的客户端
                    }

                    continue; // 监听fd处理结束，不能进入客户端处理逻辑
                }

                bool keepClientOpen = true; // 默认认为客户端连接仍然有效

                if ((eventFlags & EPOLLIN) != 0U)
                {                                          // 客户端存在可读取数据
                    keepClientOpen = handleClientReadable( // 读取并处理客户端请求
                        fileDescriptor,                    // 当前客户端fd
                        processor                          // 业务命令处理器
                    );
                }

                if (keepClientOpen &&
                    (eventFlags & EPOLLOUT) != 0U)
                {                                          // 客户端当前可以发送数据
                    keepClientOpen = handleClientWritable( // 发送输出缓冲区内容
                        fileDescriptor                     // 当前客户端fd
                    );
                }

                const bool connectionClosed = // 判断客户端是否异常或关闭
                    (eventFlags &
                     (EPOLLERR | EPOLLHUP | EPOLLRDHUP)) != 0U;

                if (!keepClientOpen || connectionClosed)
                {                                // 读写失败或连接关闭
                    closeClient(fileDescriptor); // 清理客户端fd和缓冲区
                }
            }
        }
    }
}