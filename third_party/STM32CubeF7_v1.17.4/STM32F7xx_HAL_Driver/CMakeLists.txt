cmake_minimum_required(VERSION 3.15)

set(HAL_CONF_H_DIR ${CMAKE_SOURCE_DIR}/third_party/config/HAL)

file(GLOB_RECURSE ALL_C_SOURCES "Src/*.c")

list(REMOVE_ITEM ALL_C_SOURCES
        ${CMAKE_CURRENT_SOURCE_DIR}/Src/stm32f7xx_hal_msp_template.c
        ${CMAKE_CURRENT_SOURCE_DIR}/Src/stm32f7xx_hal_timebase_rtc_alarm_template.c
        ${CMAKE_CURRENT_SOURCE_DIR}/Src/stm32f7xx_hal_timebase_rtc_wakeup_template.c
        ${CMAKE_CURRENT_SOURCE_DIR}/Src/stm32f7xx_hal_timebase_tim_template.c
)

add_library(hal STATIC
        ${ALL_C_SOURCES}
)

target_include_directories(hal PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/Inc/
        ${HAL_CONF_H_DIR}
)

target_link_libraries(hal PUBLIC cmsis)

# IDMA SDMMC на Cortex-M7 с -O3 не завершает передачу: колбэк не приходит,
# ожидание в diskio истекает. На -O0 тот же HAL работает.
set_source_files_properties(
        ${CMAKE_CURRENT_SOURCE_DIR}/Src/stm32f7xx_hal_sd.c
        PROPERTIES COMPILE_OPTIONS "-O0"
)
