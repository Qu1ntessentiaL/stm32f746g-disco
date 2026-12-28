/**
 * @file cmd_machine.c
 * @brief Переключение UART из интерактивного терминала в машинный протокол.
 */

#include "shell.h"
#include "shell_cmd.h"

static WSH_SHELL_RET_STATE_t MachineEnter(const ShellArg_t* pcArg) {
    (void)pcArg;

    /* Выбор сразу пишется в EEPROM: иначе следующий reset вернул бы прежний
     * режим, и host/терминал расходились бы с ожиданием оператора. */
    Shell_SelectMachineMode(true);

    return WSH_SHELL_RET_STATE_SUCCESS;
}

/* clang-format off */
#define CMD_MACHINE_OPTS(X)                                                        \
    X(WSH_SHELL_OPT_NO(WSH_SHELL_OPT_ACCESS_EXECUTE,                              \
                       "Enter key=value mode and remember it; leave with human or exit"), \
      MachineEnter)
/* clang-format on */

SHELL_COMMAND(machine, WSH_SHELL_CMD_GROUP_USER,
              "Key=value UART for a host; leave with human or exit", CMD_MACHINE_OPTS);
