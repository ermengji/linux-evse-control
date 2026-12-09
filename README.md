# Linux EVSE Control

基于 C++17 的 Linux 充电桩控制服务，模拟充电枪从插枪、车辆就绪、开始充电、停止充电到拔枪的完整业务流程。

项目重点展示 Linux 网络编程、epoll、多线程、线程池、SQLite 持久化以及可靠的业务状态管理。

## 项目架构

```text
TCP Client / Unix Socket Client
            |
            v
    epoll Event Loop
            |
            v
   JSON Command Processor
            |
            v
    Charger Controller
            |
            v
    Charger Service
       |           |
       v           v
 Billing Engine  SQLite Store

