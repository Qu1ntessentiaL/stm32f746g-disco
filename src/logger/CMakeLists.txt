# Журнал с выводом в консоль шелла и счётчик времени работы.
#
# Это не ярус, а сквозная служба: в журнал пишут и app, и ports, и drivers,
# поэтому модуль лежит ниже всех них и не зависит ни от одного слоя проекта -
# только от wsh-shell (макросы вывода и разбор состояния консоли) и от ядра
# FreeRTOS (очередь записей и счётчик тиков).
#
# Запись из любого контекста только ставит сообщение в очередь. Печатает его
# задача шелла, вызывая Shell_LogPump() между разборами команд: только она
# знает, где сейчас курсор и что набрано в строке ввода, и умеет перерисовать
# приглашение после вывода.

add_library(logger
    OBJECT
        ${CMAKE_CURRENT_LIST_DIR}/shell_log.c
        ${CMAKE_CURRENT_LIST_DIR}/shell_uptime.c
)

target_include_directories(logger
    PUBLIC
        ${CMAKE_CURRENT_LIST_DIR}
)

# wsh-shell здесь PUBLIC: shell_log.h отдаёт наружу WshShell_t в сигнатуре
# Shell_LogPump() и уровни, окрашенные макросами цвета из wsh-shell.
target_link_libraries(logger
    PUBLIC
        wsh-shell
    PRIVATE
        # Порог уровня и разрешение вывода - настраиваемые параметры, поэтому
        # они переживают перезагрузку вместе с остальными.
        settings
        freertos_kernel
)
