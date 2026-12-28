/**
 * @file cmd_log.c
 * @brief Управление журналом: вывод, порог уровня и фильтр по тегу.
 */

#include "shell_cmd.h"
#include "shell_log.h"

static WSH_SHELL_RET_STATE_t LogShow(const ShellArg_t* pcArg) {
    (void)pcArg;

    const char* pcFilter = Shell_LogGetTagFilter();

    WSH_SHELL_PRINT_INFO("Output: %s\r\n", Shell_LogIsEnabled() ? "on" : "off");
    WSH_SHELL_PRINT_INFO("Level:  %s and above\r\n",
                         Shell_LogLevelName(Shell_LogGetLevel()));
    WSH_SHELL_PRINT_INFO("Tag:    %s\r\n", (pcFilter[0] != '\0') ? pcFilter : "any");

    return WSH_SHELL_RET_STATE_SUCCESS;
}

static WSH_SHELL_RET_STATE_t LogEnable(const ShellArg_t* pcArg) {
    (void)pcArg;

    Shell_LogSetEnabled(true);
    WSH_SHELL_PRINT_INFO("Log output enabled\r\n");

    return WSH_SHELL_RET_STATE_SUCCESS;
}

static WSH_SHELL_RET_STATE_t LogDisable(const ShellArg_t* pcArg) {
    (void)pcArg;

    Shell_LogSetEnabled(false);
    WSH_SHELL_PRINT_INFO("Log output disabled\r\n");

    return WSH_SHELL_RET_STATE_SUCCESS;
}

static WSH_SHELL_RET_STATE_t LogLevel(const ShellArg_t* pcArg) {
    ShellLog_Level_t level;

    if (!Shell_LogLevelParse(pcArg->Text, &level)) {
        WSH_SHELL_PRINT_ERR("Unknown level '%s'; use debug, info, warn or error\r\n",
                            pcArg->Text);
        return WSH_SHELL_RET_STATE_ERR_PARAM;
    }

    Shell_LogSetLevel(level);
    WSH_SHELL_PRINT_INFO("Level set to %s and above\r\n", Shell_LogLevelName(level));

    return WSH_SHELL_RET_STATE_SUCCESS;
}

static WSH_SHELL_RET_STATE_t LogTag(const ShellArg_t* pcArg) {
    /* "any" - способ снять фильтр, не изобретая для этого отдельную опцию:
     * пустую строку как значение шелл не пропустит. */
    const bool clear = (WSH_SHELL_STRCMP(pcArg->Text, "any") == 0);

    Shell_LogSetTagFilter(clear ? NULL : pcArg->Text);

    if (clear) {
        WSH_SHELL_PRINT_INFO("Tag filter removed\r\n");
    } else {
        WSH_SHELL_PRINT_INFO("Showing tags starting with '%s'\r\n", pcArg->Text);
    }

    return WSH_SHELL_RET_STATE_SUCCESS;
}

static WSH_SHELL_RET_STATE_t LogTest(const ShellArg_t* pcArg) {
    (void)pcArg;

    /* По одному сообщению на уровень: видно и раскраску, и то, где сейчас
     * стоит порог - лишние уровни просто не появятся. */
    Shell_LogWrite(SHELL_LOG_LEVEL_DEBUG, "test", "debug message");
    Shell_LogWrite(SHELL_LOG_LEVEL_INFO, "test", "info message");
    Shell_LogWrite(SHELL_LOG_LEVEL_WARN, "test", "warning message");
    Shell_LogWrite(SHELL_LOG_LEVEL_ERROR, "test", "error message");

    return WSH_SHELL_RET_STATE_SUCCESS;
}

/* clang-format off */
#define CMD_LOG_OPTS(X)                                                              \
    X(WSH_SHELL_OPT_NO(WSH_SHELL_OPT_ACCESS_READ, "Show current log settings"),       \
      LogShow)                                                                       \
    X(WSH_SHELL_OPT_WO_PARAM(WSH_SHELL_OPT_ACCESS_WRITE, "-e", "--enable",            \
                             "Enable log output"),                                    \
      LogEnable)                                                                     \
    X(WSH_SHELL_OPT_WO_PARAM(WSH_SHELL_OPT_ACCESS_WRITE, "-d", "--disable",           \
                             "Disable log output"),                                   \
      LogDisable)                                                                    \
    X(WSH_SHELL_OPT_STR(WSH_SHELL_OPT_ACCESS_WRITE, "-l", "--level",                  \
                        "Keep this level and above: debug, info, warn, error"),       \
      LogLevel)                                                                      \
    X(WSH_SHELL_OPT_STR(WSH_SHELL_OPT_ACCESS_WRITE, "-t", "--tag",                    \
                        "Show tags starting with this text, or any to clear"),        \
      LogTag)                                                                        \
    X(WSH_SHELL_OPT_WO_PARAM(WSH_SHELL_OPT_ACCESS_EXECUTE, "-T", "--test",            \
                             "Emit one message of each level"),                       \
      LogTest)
/* clang-format on */

SHELL_COMMAND(log, WSH_SHELL_CMD_GROUP_USER, "Log output, level threshold and tag filter",
              CMD_LOG_OPTS);
