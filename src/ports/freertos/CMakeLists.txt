add_library(port_freertos OBJECT
        ${CMAKE_CURRENT_LIST_DIR}/hooks.c
        ${CMAKE_CURRENT_LIST_DIR}/idle_task.c
        ${CMAKE_CURRENT_LIST_DIR}/timer_task.c
)
target_include_directories(port_freertos PUBLIC ${CMAKE_CURRENT_LIST_DIR})
target_link_libraries(port_freertos PUBLIC freertos_kernel PRIVATE platform)
