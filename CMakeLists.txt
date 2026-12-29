cmake_minimum_required(VERSION 3.15)

set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

project(stm32f746g-disco
        VERSION 1.0.0
        LANGUAGES C CXX ASM
)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)

if (NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Debug CACHE STRING "Build type" FORCE)
endif ()

set(CMAKE_INTERPROCEDURAL_OPTIMIZATION OFF)

list(APPEND CMAKE_MODULE_PATH ${CMAKE_SOURCE_DIR}/cmake)

include(GitVersion)
add_firmware_version_target()

include(ThirdParty)
configure_all_third_party_libraries()

add_executable(${PROJECT_NAME})
set_target_properties(${PROJECT_NAME} PROPERTIES LINKER_LANGUAGE C)

add_subdirectory(eez-ui)
add_subdirectory(src)

target_link_libraries(${PROJECT_NAME}
    PUBLIC
        freertos_kernel
        lvgl
        fatfs
)

include(PostBuild)
add_firmware_post_build_commands(${PROJECT_NAME})
add_disasm_target(${PROJECT_NAME})
add_symbol_sizes_target(${PROJECT_NAME})
add_symbol_addresses_target(${PROJECT_NAME})
add_text_info_target(${PROJECT_NAME})
add_erase_flash_target()
add_flash_target(${PROJECT_NAME})

message(STATUS "")
message(STATUS "======= Build Configuration =======")
message(STATUS "Project:      ${PROJECT_NAME} v${PROJECT_VERSION}")
message(STATUS "Generator:    ${CMAKE_GENERATOR}")
message(STATUS "Binary dir:   ${CMAKE_BINARY_DIR}")
message(STATUS "Build Type:   ${CMAKE_BUILD_TYPE}")
message(STATUS "Toolchain:    ${CMAKE_C_COMPILER_ID}")
message(STATUS "C Standard:   ${CMAKE_C_STANDARD}")
message(STATUS "===================================")
message(STATUS "")
