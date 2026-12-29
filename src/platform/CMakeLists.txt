add_library(mem_layout INTERFACE)
target_include_directories(mem_layout INTERFACE ${CMAKE_CURRENT_LIST_DIR}/mem)

add_library(platform OBJECT
        ${CMAKE_CURRENT_LIST_DIR}/startup_stm32f746xx.s
        ${CMAKE_CURRENT_LIST_DIR}/system_stm32f7xx.c
        ${CMAKE_CURRENT_LIST_DIR}/clock_config.c
        ${CMAKE_CURRENT_LIST_DIR}/error_handler.c
        ${CMAKE_CURRENT_LIST_DIR}/fault_record.c
        ${CMAKE_CURRENT_LIST_DIR}/fw_info.c
        ${CMAKE_CURRENT_LIST_DIR}/hal_msp.c
        ${CMAKE_CURRENT_LIST_DIR}/hal_timebase_tim.c
        ${CMAKE_CURRENT_LIST_DIR}/mpu.c
        ${CMAKE_CURRENT_LIST_DIR}/periph_init.c
        ${CMAKE_CURRENT_LIST_DIR}/reset_cause.c
        ${CMAKE_CURRENT_LIST_DIR}/syscalls.c
        ${CMAKE_CURRENT_LIST_DIR}/sysmem.c
        ${CMAKE_CURRENT_LIST_DIR}/watchdog.c
)

target_include_directories(platform PUBLIC ${CMAKE_CURRENT_LIST_DIR})
target_link_libraries(platform PUBLIC mem_layout hal PRIVATE freertos_kernel)
apply_firmware_version_to_sources(platform ${CMAKE_CURRENT_LIST_DIR}/fw_info.c)
