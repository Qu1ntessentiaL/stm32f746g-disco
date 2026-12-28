cmake_minimum_required(VERSION 3.15)

add_library(cmsis INTERFACE)

target_include_directories(cmsis INTERFACE
        Core/Include
        Device/ST/STM32F7xx/Include
        ${CMAKE_SOURCE_DIR}/third_party/config/HAL
)

target_compile_definitions(cmsis INTERFACE
        -DSTM32F746xx
)
