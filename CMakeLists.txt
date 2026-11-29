cmake_minimum_required(VERSION 3.16) # 要求使用3.16或更高版本的CMake

project(                               # 开始定义项目基本信息
    linux_evse_control                 # 设置项目名称
    VERSION 0.1.0                      # 设置当前项目版本为0.1.0
    LANGUAGES CXX                      # 声明这个项目当前使用C++语言
)                                      # project项目定义结束

set(CMAKE_CXX_STANDARD 17)             # 要求编译器使用C++17标准
set(CMAKE_CXX_STANDARD_REQUIRED ON)    # 如果编译器不支持C++17就直接报错
set(CMAKE_CXX_EXTENSIONS OFF)          # 禁止依赖GNU私有扩展，尽量使用标准C++

add_library(                            # 定义一个可供其他目标链接的程序库
    charger_core                       # 设置程序库目标名称为charger_core
    STATIC                             # 将它构建成静态库
    src/charger_service.cpp            # 指定当前业务库包含的源文件
)                                      # charger_core静态库定义结束

target_include_directories(             # 配置charger_core使用的头文件目录
    charger_core                        # 指定要配置的目标是charger_core
    PUBLIC                              # 当前目标和链接它的目标都能使用该目录
    ${CMAKE_CURRENT_SOURCE_DIR}/include # 指定项目include目录的绝对路径
)                                      # 头文件目录配置结束

add_executable(                         # 定义一个可以直接运行的程序
    charger_service_test               # 设置测试程序目标名称
    tests/charger_service_test.cpp      # 指定测试程序的源文件
)                                      # 测试可执行程序定义结束

target_link_libraries(                  # 配置测试程序需要链接的程序库
    charger_service_test               # 指定要配置的目标是测试程序
    PRIVATE                             # charger_core只由这个测试目标内部使用
    charger_core                       # 将测试程序与业务静态库链接
)                                      # 程序库链接配置结束

if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang") # 判断当前是否使用GCC或Clang编译器
    target_compile_options(             # 为charger_core添加编译警告选项
        charger_core                    # 指定配置charger_core目标
        PRIVATE                         # 警告选项不传播给链接它的其他目标
        -Wall                           # 开启常用编译警告
        -Wextra                         # 开启额外编译警告
        -Wpedantic                      # 检查不符合标准C++的扩展写法
    )                                  # charger_core编译选项配置结束

    target_compile_options(             # 为测试程序添加相同的编译警告
        charger_service_test            # 指定配置测试程序目标
        PRIVATE                         # 这些选项只对测试程序生效
        -Wall                           # 开启常用编译警告
        -Wextra                         # 开启额外编译警告
        -Wpedantic                      # 检查标准兼容性问题
    )                                  # 测试程序编译选项配置结束
endif()                                # 编译器类型判断结束

enable_testing()                        # 启用CMake自带的CTest测试功能

add_test(                               # 向CTest注册一个可以运行的测试
    NAME charger_service_core           # 测试现在覆盖初始状态和插枪状态转换
    COMMAND charger_service_test         # 指定测试时运行哪个可执行程序
)                                      # 测试注册结束