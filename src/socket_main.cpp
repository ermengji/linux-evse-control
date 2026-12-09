#include "command_processor.h" // 引入完整JSON业务处理器
#include "unix_socket_server.h" // 引入Unix Socket服务器
#include "sqlite_store.h"

#include <exception> // 使用std::exception捕获启动和运行异常
#include <iostream> // 使用标准输出和标准错误输出

int main() { // Socket服务器程序入口
    try { // 捕获服务器启动和运行期间的异常
        evse::SqliteStore store ("charging.db");
        evse::CommandProcessor processor(1,&store);

        evse::UnixSocketServer server( // 创建Unix Socket服务器
            "/tmp/linux-evse-control.sock" // 指定客户端连接使用的Socket路径
        ); // 服务器构造完成后已经执行socket、bind和listen

        std::cout // 向终端输出服务器启动信息
            << "EVSE server listening on " // 输出提示文本
            << "/tmp/linux-evse-control.sock" // 输出实际Socket路径
            << std::endl; // 换行并立即刷新输出缓冲区

        server.serve(processor); // 进入accept循环并持续处理客户端请求
    } catch (const std::exception &exception) { // 捕获标准异常
        std::cerr // 向标准错误输出打印失败原因
            << "EVSE server failed: " // 输出错误前缀
            << exception.what() // 输出异常携带的具体原因
            << std::endl; // 换行并刷新错误输出

        return 1; // 使用非0退出码表示服务器异常退出
    } // 异常处理结束

    return 0; // 正常结束时返回0
} // main函数结束