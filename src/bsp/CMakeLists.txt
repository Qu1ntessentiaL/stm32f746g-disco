set(DISCO_BSP ${CMAKE_SOURCE_DIR}/third_party/STM32CubeF7_v1.17.4/BSP)

file(GLOB SRC_DISCO ${DISCO_BSP}/STM32746G-Discovery/*.c)

add_library(bsp OBJECT
        ${CMAKE_CURRENT_LIST_DIR}/qspi_flash.c
        ${CMAKE_CURRENT_LIST_DIR}/bsp_fonts_stub.c
        ${DISCO_BSP}/Components/ft5336/ft5336.c
        ${SRC_DISCO}
)

target_include_directories(bsp PUBLIC
        ${CMAKE_CURRENT_LIST_DIR}
        ${DISCO_BSP}/Components/Common
        ${DISCO_BSP}/Components/rk043fn48h
        ${DISCO_BSP}/Components/ft5336
        ${DISCO_BSP}/Components/w25q128j
        ${DISCO_BSP}/Fonts
        ${DISCO_BSP}/STM32746G-Discovery
)

target_compile_definitions(bsp PUBLIC USE_STM32746G_DISCO_REVC03)
target_link_libraries(bsp PUBLIC hal PRIVATE platform freertos_kernel)
