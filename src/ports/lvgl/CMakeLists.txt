add_library(port_lvgl OBJECT
        ${CMAKE_CURRENT_LIST_DIR}/lvgl_port_tft.c
        ${CMAKE_CURRENT_LIST_DIR}/lvgl_port_touchpad.c
)
target_include_directories(port_lvgl PUBLIC ${CMAKE_CURRENT_LIST_DIR})
target_link_libraries(port_lvgl PRIVATE lvgl bsp freertos_kernel mem_layout platform)
