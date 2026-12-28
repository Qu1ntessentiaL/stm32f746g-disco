function(add_stm32_hal)
    set(STM32_CUBE_F7_DIR ${CMAKE_SOURCE_DIR}/third_party/STM32CubeF7_v1.17.4)
    add_subdirectory(${STM32_CUBE_F7_DIR}/CMSIS)
    add_subdirectory(${STM32_CUBE_F7_DIR}/STM32F7xx_HAL_Driver)
    message(STATUS "STM32 HAL: Configured from ${STM32_CUBE_F7_DIR}")
endfunction()

function(add_lvgl_library)
    set(LV_CONF_BUILD_DISABLE_EXAMPLES ON CACHE BOOL "" FORCE)
    set(LV_CONF_BUILD_DISABLE_DEMOS ON CACHE BOOL "" FORCE)
    set(LV_CONF_BUILD_DISABLE_THORVG_INTERNAL ON CACHE BOOL "" FORCE)
    add_compile_definitions(LV_CONF_PATH=${CMAKE_SOURCE_DIR}/third_party/config/lvgl/lv_conf.h)
    add_subdirectory(${CMAKE_SOURCE_DIR}/third_party/lvgl)
    target_include_directories(lvgl PUBLIC ${CMAKE_SOURCE_DIR}/third_party/config/lvgl)
    get_target_property(LVGL_SOURCES lvgl SOURCES)
    list(FILTER LVGL_SOURCES EXCLUDE REGEX "\\.cpp$")
    set_target_properties(lvgl PROPERTIES SOURCES "${LVGL_SOURCES}")
    message(STATUS "LVGL: Configured")
endfunction()

function(add_freertos_library)
    set(FREERTOS_KERNEL_PATH ${CMAKE_SOURCE_DIR}/third_party/FreeRTOS-Kernel)
    add_library(freertos_config INTERFACE)
    target_include_directories(freertos_config
        INTERFACE
            ${CMAKE_SOURCE_DIR}/third_party/config/FreeRTOS
    )
    set(FREERTOS_HEAP "4" CACHE STRING "" FORCE)
    set(FREERTOS_PORT "GCC_ARM_CM7" CACHE STRING "" FORCE)
    add_subdirectory(${FREERTOS_KERNEL_PATH})
    target_link_libraries(freertos_kernel PRIVATE freertos_config)
    message(STATUS "FreeRTOS: Configured with heap_${FREERTOS_HEAP} and ${FREERTOS_PORT} port")
endfunction()

function(add_wsh_shell_library)
    set(WSH_SHELL_DIR ${CMAKE_SOURCE_DIR}/third_party/wsh-shell)
    add_library(wsh-shell-config INTERFACE)
    target_include_directories(wsh-shell-config
        INTERFACE
            ${CMAKE_SOURCE_DIR}/third_party/config/wsh-shell
    )
    file(GLOB WSH_SHELL_SOURCES ${WSH_SHELL_DIR}/src/*.c)
    add_library(wsh-shell STATIC ${WSH_SHELL_SOURCES})
    target_include_directories(wsh-shell PUBLIC ${WSH_SHELL_DIR}/src)
    target_compile_definitions(wsh-shell
        PRIVATE
            $<$<CONFIG:Debug>:WSH_SHELL_DEBUG_ENABLE>
            $<$<CONFIG:Debug>:WSH_SHELL_ASSERT_ENABLE>
        PUBLIC
            $<$<CONFIG:Debug>:DEBUG_ENABLE=1>
    )
    target_link_libraries(wsh-shell PUBLIC wsh-shell-config)
    apply_firmware_version_to_sources(wsh-shell ${WSH_SHELL_DIR}/src/wsh_shell.c)
    message(STATUS "wsh-shell: Configured")
endfunction()

function(add_fatfs_library)
    add_subdirectory(${CMAKE_SOURCE_DIR}/third_party/STM32CubeF7_v1.17.4/FatFs)
    message(STATUS "FatFs configured")
endfunction()

macro(configure_all_third_party_libraries)
    message(STATUS "===== Configuring Third-Party Libraries =====")
    add_stm32_hal()
    add_lvgl_library()
    add_freertos_library()
    add_wsh_shell_library()
    add_fatfs_library()
    message(STATUS "===== Third-Party Libraries Configured =====")
endmacro()
