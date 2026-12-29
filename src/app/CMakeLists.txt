target_sources(${CMAKE_PROJECT_NAME} PRIVATE
        ${CMAKE_CURRENT_LIST_DIR}/main.c
        ${CMAKE_CURRENT_LIST_DIR}/interrupts.c
        ${CMAKE_CURRENT_LIST_DIR}/tasks.c
        ${CMAKE_CURRENT_LIST_DIR}/ui_task.c
        ${CMAKE_CURRENT_LIST_DIR}/led_task.c
)
target_include_directories(${CMAKE_PROJECT_NAME} PRIVATE ${CMAKE_CURRENT_LIST_DIR})
target_link_libraries(${CMAKE_PROJECT_NAME} PRIVATE
        platform bsp logger settings drivers port_freertos port_lvgl port_fatfs shell eez_ui periph
)
