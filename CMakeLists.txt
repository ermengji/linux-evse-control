cmake_minimum_required(VERSION 3.16)

project(linux_evse_control LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

enable_testing()

add_library(
    charger_core
    STATIC
    src/charger_service.cpp
    src/billing_engine.cpp
    src/charger_controller.cpp
    src/json_command_codec.cpp
    src/command_processor.cpp
    src/unix_socket_server.cpp
    src/sqlite_store.cpp
    src/tcp_socket_server.cpp
    src/thread_pool.cpp

)

find_package(
    Python3
    REQUIRED
    COMPONENTS Interpreter
)
find_package(SQLite3 REQUIRED)

target_include_directories(
    charger_core
    PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/include
)

target_compile_options(
    charger_core
    PRIVATE
    -Wall
    -Wextra
    -Wpedantic
)

add_executable(
    charger_service_test
    tests/charger_service_test.cpp
)

target_link_libraries(
    charger_service_test
    PRIVATE
    charger_core

)
target_link_libraries(
    charger_core
    PUBLIC
        SQLite::SQLite3
)
target_compile_options(
    charger_service_test
    PRIVATE
    -Wall
    -Wextra
    -Wpedantic
)

add_executable(
    billing_engine_test
    tests/billing_engine_test.cpp
)

target_link_libraries(
    billing_engine_test
    PRIVATE
    charger_core
)

target_compile_options(
    billing_engine_test
    PRIVATE
    -Wall
    -Wextra
    -Wpedantic
)

add_test(
    NAME charger_service_core
    COMMAND charger_service_test
)

add_test(
    NAME billing_engine_core
    COMMAND billing_engine_test
)

add_executable(
    charger_controller_test
    tests/charger_controller_test.cpp
)

target_link_libraries(
    charger_controller_test
    PRIVATE
    charger_core
)

target_compile_options(
    charger_controller_test
    PRIVATE
    -Wall
    -Wextra
    -Wpedantic
)

add_test(
    NAME charger_controller_core
    COMMAND charger_controller_test
)

add_executable(
    json_command_codec_test
    tests/json_command_codec_test.cpp
)

target_link_libraries(
    json_command_codec_test
    PRIVATE
    charger_core
)

target_compile_options(
    json_command_codec_test
    PRIVATE
    -Wall
    -Wextra
    -Wpedantic
)

add_test(
    NAME json_command_codec_core
    COMMAND json_command_codec_test
)
add_executable(
    command_processor_test
    tests/command_processor_test.cpp
)

target_link_libraries(
    command_processor_test
    PRIVATE
    charger_core
)

target_compile_options(
    command_processor_test
    PRIVATE
    -Wall
    -Wextra
    -Wpedantic
)

add_test(
    NAME command_processor_core
    COMMAND command_processor_test
)

add_executable(
    evse_controller
    src/main.cpp
)

target_link_libraries(
    evse_controller
    PRIVATE
    charger_core
)

target_compile_options(
    evse_controller
    PRIVATE
    -Wall
    -Wextra
    -Wpedantic
)
add_test(
    NAME cli_integration
    COMMAND
        ${Python3_EXECUTABLE}
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/test_cli.py
        $<TARGET_FILE:evse_controller>
)

add_executable(
    evse_socket_server
    src/socket_main.cpp
)

target_link_libraries(
    evse_socket_server
    PRIVATE
    charger_core
)

target_compile_options(
    evse_socket_server
    PRIVATE
    -Wall
    -Wextra
    -Wpedantic
)

add_executable(
    evse_tcp_server
    src/tcp_main.cpp
)

target_link_libraries(
    evse_tcp_server
    PRIVATE
        charger_core
        SQLite::SQLite3
)

add_executable(
    sqlite_store_test
    tests/sqlite_store_test.cpp
)

target_link_libraries(
    sqlite_store_test
    PRIVATE
        charger_core
        SQLite::SQLite3
)

add_test(
    NAME sqlite_store_core
    COMMAND sqlite_store_test
)

add_test(
    NAME unix_socket_integration
    COMMAND
        ${Python3_EXECUTABLE}
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/test_unix_socket.py
        $<TARGET_FILE:evse_socket_server>
)

set_tests_properties(
    unix_socket_integration
    PROPERTIES
    TIMEOUT 10
)

add_test(
    NAME unix_socket_multi_client
    COMMAND
        ${Python3_EXECUTABLE}
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/test_unix_socket_multi_client.py
        $<TARGET_FILE:evse_socket_server>
)
add_test(
    NAME graceful_shutdown
    COMMAND
        ${Python3_EXECUTABLE}
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/test_graceful_shutdown.py
        $<TARGET_FILE:evse_socket_server>
)

add_executable(
    controller_persistence_test
    tests/controller_persistence_test.cpp
)

target_link_libraries(
    controller_persistence_test
    PRIVATE
        charger_core
        SQLite::SQLite3
)

add_test(
    NAME controller_persistence_core
    COMMAND controller_persistence_test
)

add_test(
    NAME socket_sqlite_integration
    COMMAND
        ${Python3_EXECUTABLE}
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/test_socket_sqlite.py
        $<TARGET_FILE:evse_socket_server>
)

add_test(
    NAME tcp_socket_integration
    COMMAND
        ${Python3_EXECUTABLE}
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/test_tcp_socket.py
        $<TARGET_FILE:evse_tcp_server>
)

add_test(
    NAME tcp_graceful_shutdown
    COMMAND
        ${Python3_EXECUTABLE}
        ${CMAKE_SOURCE_DIR}/tests/test_tcp_graceful_shutdown.py
        $<TARGET_FILE:evse_tcp_server>
)
add_executable(
    thread_pool_test
    tests/thread_pool_test.cpp
)

target_link_libraries(
    thread_pool_test
    PRIVATE
        charger_core
)

add_test(
    NAME thread_pool_core
    COMMAND thread_pool_test
)

add_test(
    NAME tcp_request_limit
    COMMAND
        ${Python3_EXECUTABLE}
        ${CMAKE_SOURCE_DIR}/tests/test_tcp_limits.py
        $<TARGET_FILE:evse_tcp_server>
)