
## 当前功能

- 使用 `enum class` 定义充电枪有限状态
- 封装充电枪状态快照
- 校验充电枪编号
- 提供只读状态查询接口
- 使用 CMake 构建静态业务库
- 使用 CTest 运行自动化测试

## 当前状态

```text
Idle       空闲
Connected  已插枪
Charging   充电中
Finished   已结束
Fault      故障
```

当前版本只完成了领域模型和初始状态验证，状态转换业务正在实现中。

## 项目结构

```text
linux-evse-control/
├── CMakeLists.txt
├── README.md
├── include/
│   └── charger_service.h
├── src/
│   └── charger_service.cpp
└── tests/
    └── charger_service_test.cpp
```

## 构建

```bash
cmake -S . -B build
cmake --build build
```

## 测试

```bash
ctest --test-dir build --output-on-failure
```

## 已验证行为

- 可以创建合法编号的充电枪
- 新建充电枪默认处于 `Idle`
- 新建充电枪默认未插枪、车辆未就绪
- 新建充电枪没有故障和交易编号
- 非正数枪号会被拒绝

## 后续功能

- 插枪与拔枪状态转换
- 车辆就绪检查
- 启动、停止与故障处理
- 周期计费引擎
- SQLite 状态与交易持久化
- Unix Socket 与 epoll 事件循环
- PTY 电表协议与 CRC 校验
- TCP 账单上传、ACK 与断网补传
- Qt 操作界面
- Linux 驱动与 eBPF 性能观测