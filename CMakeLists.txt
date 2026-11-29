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
)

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