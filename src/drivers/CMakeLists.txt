add_library(drivers OBJECT
        ${CMAKE_CURRENT_LIST_DIR}/uart_dma_stdio.c
)
target_include_directories(drivers PUBLIC ${CMAKE_CURRENT_LIST_DIR})
target_link_libraries(drivers PUBLIC hal PRIVATE mem_layout platform freertos_kernel)
