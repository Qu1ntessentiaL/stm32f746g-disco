cmake_minimum_required(VERSION 3.15)

add_library(fatfs_config INTERFACE)
target_include_directories(fatfs_config
    INTERFACE
        ${CMAKE_SOURCE_DIR}/third_party/config/FatFs
)

add_library(fatfs STATIC
        src/ff.c
        src/ff_gen_drv.c
        src/diskio.c
        src/option/unicode.c
        ${CMAKE_SOURCE_DIR}/src/ports/fatfs/fatfs_syscall.c
)

target_include_directories(fatfs PUBLIC
        ${CMAKE_SOURCE_DIR}/third_party/config/FatFs
        ${CMAKE_CURRENT_SOURCE_DIR}/src/
)

target_link_libraries(fatfs PUBLIC fatfs_config freertos_kernel)
