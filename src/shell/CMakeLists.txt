add_library(shell OBJECT
        ${CMAKE_CURRENT_LIST_DIR}/shell.c
        ${CMAKE_CURRENT_LIST_DIR}/event_log.c
        ${CMAKE_CURRENT_LIST_DIR}/shell_cmd.c
        ${CMAKE_CURRENT_LIST_DIR}/shell_commands.c
        ${CMAKE_CURRENT_LIST_DIR}/commands/cmd_help.c
        ${CMAKE_CURRENT_LIST_DIR}/commands/cmd_system.c
        ${CMAKE_CURRENT_LIST_DIR}/commands/cmd_machine.c
        ${CMAKE_CURRENT_LIST_DIR}/commands/cmd_cfg.c
        ${CMAKE_CURRENT_LIST_DIR}/commands/cmd_log.c
        ${CMAKE_CURRENT_LIST_DIR}/commands/cmd_fs.c
        ${CMAKE_CURRENT_LIST_DIR}/commands/cmd_rtos.c
        ${CMAKE_CURRENT_LIST_DIR}/commands/cmd_gpio.c
)
target_include_directories(shell PUBLIC ${CMAKE_CURRENT_LIST_DIR})
target_link_libraries(shell PRIVATE
        wsh-shell logger settings port_freertos drivers periph bsp mem_layout platform fatfs port_fatfs
)
