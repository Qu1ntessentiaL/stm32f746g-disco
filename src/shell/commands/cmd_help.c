/**
 * @file cmd_help.c
 * @brief Перечень команд консоли.
 *
 * Библиотека умеет печатать только опции одной команды (`<команда> --help`),
 * а способа узнать, какие команды вообще есть, у неё нет. Без него консоль
 * приходится изучать по исходникам, поэтому перечень собирается здесь - по
 * тому же реестру, который линкер отдаёт шеллу при запуске.
 */

#include "shell_cmd.h"

/** Показываются только команды, доступные текущему пользователю: перечислять
 *  то, что всё равно будет отвергнуто по правам, значит вводить в заблуждение. */
static bool GroupVisible(const WshShellCmd_t* pcCmd, const WshShell_t* pcShell) {
    return (pcCmd->Groups & pcShell->CurrUser->Groups) != 0U;
}

static void PrintGroup(WshShellCmd_Table_t* pCmds, const WshShell_t* pcShell,
                       WshShell_Size_t group, const char* pcTitle, WshShell_Size_t nameWidth) {
    const WshShell_Size_t count = WshShellCmd_GetCmdNum(pCmds);
    bool titlePrinted           = false;

    for (WshShell_Size_t i = 0; i < count; i++) {
        const WshShellCmd_t* pcCmd = WshShellCmd_GetCmdByIndex(pCmds, i);

        if ((pcCmd == NULL) || ((pcCmd->Groups & group) == 0U) || !GroupVisible(pcCmd, pcShell)) {
            continue;
        }

        if (!titlePrinted) {
            WSH_SHELL_PRINT_INFO("%s:\r\n", pcTitle);
            titlePrinted = true;
        }

        WSH_SHELL_PRINT_INFO("  %-*s  %s\r\n", (int)nameWidth, pcCmd->Name, pcCmd->Descr);
    }
}

static WSH_SHELL_RET_STATE_t HelpShow(const ShellArg_t* pcArg) {
    WshShell_t* pShell          = pcArg->Shell;
    WshShellCmd_Table_t* pCmds  = &pShell->Commands;

    /* `help <команда>` - то же, что `<команда> --help`. Имя приходит вторым
     * токеном: опцией оно не является, поэтому разбор до него не добрался и
     * дошёл до обработчика опции без параметра. */
    if (pcArg->Argc >= 2U) {
        const WshShellCmd_t* pcCmd = WshShellCmd_SearchCmd(pCmds, pcArg->Argv[1]);

        if (pcCmd == NULL) {
            WSH_SHELL_PRINT_ERR("Unknown command '%s'; run 'help' for the list\r\n",
                                pcArg->Argv[1]);
            return WSH_SHELL_RET_STATE_ERR_PARAM;
        }

        WshShellCmd_PrintOptionsOverview(pcCmd);

        return WSH_SHELL_RET_STATE_SUCCESS;
    }

    /* Ширина столбца имён считается по факту, чтобы новая команда с длинным
     * именем не ломала выравнивание. */
    const WshShell_Size_t count = WshShellCmd_GetCmdNum(pCmds);
    WshShell_Size_t nameWidth   = 4U;

    for (WshShell_Size_t i = 0; i < count; i++) {
        const WshShellCmd_t* pcCmd = WshShellCmd_GetCmdByIndex(pCmds, i);

        if ((pcCmd == NULL) || !GroupVisible(pcCmd, pShell)) {
            continue;
        }

        const WshShell_Size_t len = WSH_SHELL_STRLEN(pcCmd->Name);
        if (len > nameWidth) {
            nameWidth = len;
        }
    }

    PrintGroup(pCmds, pShell, WSH_SHELL_CMD_GROUP_USER, "System", nameWidth);
    PrintGroup(pCmds, pShell, WSH_SHELL_CMD_GROUP_HARDWARE, "Hardware", nameWidth);

    WSH_SHELL_PRINT_INFO("\r\nRun 'help <command>' or '<command> --help' for options\r\n");

    return WSH_SHELL_RET_STATE_SUCCESS;
}

/* clang-format off */
#define CMD_HELP_OPTS(X)                                                             \
    X(WSH_SHELL_OPT_NO(WSH_SHELL_OPT_ACCESS_READ,                                    \
                       "List commands. Name one to show its options"),                \
      HelpShow)
/* clang-format on */

SHELL_COMMAND(help, WSH_SHELL_CMD_GROUP_USER, "List commands, or options of one command",
              CMD_HELP_OPTS);
