add_library(port_fatfs OBJECT
        ${CMAKE_CURRENT_LIST_DIR}/fatfs_mount.c
        ${CMAKE_CURRENT_LIST_DIR}/sd_diskio_dma.c
)
target_include_directories(port_fatfs PUBLIC ${CMAKE_CURRENT_LIST_DIR})
target_link_libraries(port_fatfs PUBLIC fatfs bsp PRIVATE logger freertos_kernel mem_layout)
