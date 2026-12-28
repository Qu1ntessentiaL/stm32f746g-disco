#include "shell_log.h"

#include <stdio.h>
#include <string.h>

#include "FreeRTOS.h"
#include "queue.h"
#include "settings.h"
#include "shell_uptime.h"

#ifndef SHELL_LOG_QUEUE_LEN
#define SHELL_LOG_QUEUE_LEN 16
#endif

typedef struct {
    ShellLog_Level_t Level;
    char Tag[SHELL_LOG_TAG_LEN];
    char Text[SHELL_LOG_MESSAGE_LEN];
} ShellLog_Record_t;

static StaticQueue_t ShellLog_QueueControl;
static uint8_t ShellLog_QueueStorage[SHELL_LOG_QUEUE_LEN * sizeof(ShellLog_Record_t)];
static QueueHandle_t ShellLog_Queue = NULL;

/** Фильтр по тегу. Живёт только до перезагрузки: он нужен, пока разбираются с
 *  одним модулем, и сохранять его между запусками было бы скорее ловушкой. */
static char ShellLog_TagFilter[SHELL_LOG_TAG_LEN] = {0};
static ShellLog_KeepFn ShellLog_Keep;

/* Порог уровня и общее разрешение вывода - настраиваемые параметры: их
 * значения переживают перезагрузку, поэтому "включить отладочный вывод" не
 * нужно повторять после каждого сброса платы. */
/* Описания параметров - часть вывода консоли, поэтому они на её языке, а не на
 * языке комментариев. */
SETTING_BOOL(Setting_LogEnabled, "log.enabled", "Print log messages", true);
SETTING_U32(Setting_LogLevel, "log.level", "Log threshold: 0 debug, 1 info, 2 warn, 3 error",
            SHELL_LOG_LEVEL_INFO, SHELL_LOG_LEVEL_DEBUG, SHELL_LOG_LEVEL_ERROR);

static const char* ShellLog_LevelColor(ShellLog_Level_t level) {
    switch (level) {
        case SHELL_LOG_LEVEL_DEBUG:
            return WSH_SHELL_COLOR_CYAN;
        case SHELL_LOG_LEVEL_INFO:
            return WSH_SHELL_COLOR_WHITE;
        case SHELL_LOG_LEVEL_WARN:
            return WSH_SHELL_COLOR_YELLOW;
        case SHELL_LOG_LEVEL_ERROR:
            return WSH_SHELL_COLOR_RED;
        default:
            return WSH_SHELL_COLOR_WHITE;
    }
}

static char ShellLog_LevelChar(ShellLog_Level_t level) {
    switch (level) {
        case SHELL_LOG_LEVEL_DEBUG:
            return 'D';
        case SHELL_LOG_LEVEL_INFO:
            return 'I';
        case SHELL_LOG_LEVEL_WARN:
            return 'W';
        case SHELL_LOG_LEVEL_ERROR:
            return 'E';
        default:
            return '?';
    }
}

static bool ShellLog_EndsWithNewLine(const char* text) {
    const size_t len = strlen(text);
    return (len > 0U) && ((text[len - 1U] == '\n') || (text[len - 1U] == '\r'));
}

static void ShellLog_PrintCommandLine(const WshShell_t* pShell) {
    const bool passwordInput =
        !WshShell_IsAuth((WshShell_t*)pShell) && (pShell->TmpAuth.Login[0] != '\0') &&
        (pShell->TmpAuth.Pass[0] == '\0');

    if (passwordInput) {
        for (WshShell_Size_t i = 0; i < pShell->CommandLine.Len; i++) {
            WSH_SHELL_PRINT("*");
        }
    } else {
        WSH_SHELL_PRINT("%s", pShell->CommandLine.Buff);
    }

    for (WshShell_Size_t i = pShell->CommandLine.CursorPos; i < pShell->CommandLine.Len; i++) {
        WSH_SHELL_PRINT(WSH_SHELL_ESC_ARROW_LEFT);
    }
}

static void ShellLog_RedrawPrompt(const WshShell_t* pShell) {
    if (pShell == NULL) {
        return;
    }

    if (WshShell_IsAuth((WshShell_t*)pShell)) {
        WSH_SHELL_PRINT("%s", pShell->PS1);
        ShellLog_PrintCommandLine(pShell);
        return;
    }

    if (pShell->PromptWait.Handler == WshShellPromptWait_Enter) {
        WSH_SHELL_PRINT_SYS(WSH_SHELL_PRESS_ENTER_TO_LOG_IN_STR "\r\n");
        return;
    }

    if (pShell->TmpAuth.Login[0] == '\0') {
        WSH_SHELL_PRINT_SYS("Login: ");
    } else if (pShell->TmpAuth.Pass[0] == '\0') {
        WSH_SHELL_PRINT_SYS("Password: ");
    }

    ShellLog_PrintCommandLine(pShell);
}

bool Shell_LogInit(void) {
    if (ShellLog_Queue != NULL) {
        return true;
    }

    ShellLog_Queue = xQueueCreateStatic(SHELL_LOG_QUEUE_LEN,
                                        sizeof(ShellLog_Record_t),
                                        ShellLog_QueueStorage,
                                        &ShellLog_QueueControl);
    return ShellLog_Queue != NULL;
}

void Shell_LogSetEnabled(bool enabled) {
    Setting_LogEnabled = enabled;
}

bool Shell_LogIsEnabled(void) {
    return Setting_LogEnabled;
}

ShellLog_Level_t Shell_LogGetLevel(void) {
    return (ShellLog_Level_t)Setting_LogLevel;
}

void Shell_LogSetLevel(ShellLog_Level_t level) {
    Setting_LogLevel = (uint32_t)level;
}

void Shell_LogSetTagFilter(const char* pcPrefix) {
    if ((pcPrefix == NULL) || (pcPrefix[0] == '\0')) {
        ShellLog_TagFilter[0] = '\0';
        return;
    }

    strncpy(ShellLog_TagFilter, pcPrefix, sizeof(ShellLog_TagFilter) - 1U);
    ShellLog_TagFilter[sizeof(ShellLog_TagFilter) - 1U] = '\0';
}

const char* Shell_LogGetTagFilter(void) {
    return ShellLog_TagFilter;
}

const char* Shell_LogLevelName(ShellLog_Level_t level) {
    switch (level) {
        case SHELL_LOG_LEVEL_DEBUG:
            return "debug";
        case SHELL_LOG_LEVEL_INFO:
            return "info";
        case SHELL_LOG_LEVEL_WARN:
            return "warn";
        case SHELL_LOG_LEVEL_ERROR:
            return "error";
        default:
            return "?";
    }
}

bool Shell_LogLevelParse(const char* pcName, ShellLog_Level_t* pLevel) {
    if ((pcName == NULL) || (pLevel == NULL)) {
        return false;
    }

    for (int level = SHELL_LOG_LEVEL_DEBUG; level <= SHELL_LOG_LEVEL_ERROR; level++) {
        if (strcmp(pcName, Shell_LogLevelName((ShellLog_Level_t)level)) == 0) {
            *pLevel = (ShellLog_Level_t)level;
            return true;
        }
    }

    return false;
}

/** Проверяет тег сообщения против действующего фильтра. */
static bool ShellLog_TagPasses(const char* pcTag) {
    if (ShellLog_TagFilter[0] == '\0') {
        return true;
    }

    /* Сообщения без тега при включённом фильтре не проходят: фильтр ставят,
     * чтобы остался только один модуль, и безымянный вывод в этот отбор не
     * попадает. */
    if (pcTag == NULL) {
        return false;
    }

    return strncmp(pcTag, ShellLog_TagFilter, strlen(ShellLog_TagFilter)) == 0;
}

void Shell_LogSetKeep(ShellLog_KeepFn fn) {
    ShellLog_Keep = fn;
}

bool Shell_LogVWrite(ShellLog_Level_t level, const char* pcTag, const char* fmt, va_list args) {
    if ((ShellLog_Queue == NULL) || (fmt == NULL)) {
        return false;
    }

    /* debug и info по-прежнему отсекаются до форматирования: в горячем цикле
     * у выключенного сообщения не должно быть цены. warn и error форматируются
     * всегда, когда их кто-то сохраняет, — фильтр консоли на карту не распространяется. */
    const bool keep = (ShellLog_Keep != NULL) && (level >= SHELL_LOG_LEVEL_WARN);
    const bool show = Setting_LogEnabled && ((uint32_t)level >= Setting_LogLevel) &&
                      ShellLog_TagPasses(pcTag);
    if (!keep && !show) {
        return false;
    }

    ShellLog_Record_t record = {
        .Level = level,
        .Tag = {0},
        .Text = {0},
    };

    if (pcTag != NULL) {
        strncpy(record.Tag, pcTag, sizeof(record.Tag) - 1U);
    }

    const int written = vsnprintf(record.Text, sizeof(record.Text), fmt, args);
    if (written < 0) {
        return false;
    }

    if (keep) {
        ShellLog_Keep(level, record.Tag, record.Text);
    }

    if (!show) {
        return false;
    }

    return xQueueSend(ShellLog_Queue, &record, 0) == pdPASS;
}

bool Shell_LogWrite(ShellLog_Level_t level, const char* pcTag, const char* fmt, ...) {
    va_list args;
    va_start(args, fmt);
    const bool queued = Shell_LogVWrite(level, pcTag, fmt, args);
    va_end(args);
    return queued;
}

void Shell_LogDiscard(void) {
    if (ShellLog_Queue == NULL) {
        return;
    }

    ShellLog_Record_t record;
    while (xQueueReceive(ShellLog_Queue, &record, 0) == pdPASS) {}
}

void Shell_LogPump(WshShell_t* pShell) {
    if (ShellLog_Queue == NULL) {
        return;
    }

    ShellLog_Record_t record;
    bool printed = false;
    while (xQueueReceive(ShellLog_Queue, &record, 0) == pdPASS) {
        if (!printed) {
            WSH_SHELL_PRINT("\r" WSH_SHELL_ESC_CLEAR_RIGHT_FROM_CURS);
            printed = true;
        }

        char uptime[24] = {0};
        Shell_UptimeFormat(uptime, sizeof(uptime), true);

        WSH_SHELL_PRINT("%s[%s] [%c] ",
                        ShellLog_LevelColor(record.Level),
                        uptime,
                        ShellLog_LevelChar(record.Level));

        if (record.Tag[0] != '\0') {
            WSH_SHELL_PRINT("[%s] ", record.Tag);
        }

        WSH_SHELL_PRINT("%s" WSH_SHELL_ESC_RESET_STYLE, record.Text);

        if (!ShellLog_EndsWithNewLine(record.Text)) {
            WSH_SHELL_PRINT(WSH_SHELL_END_LINE);
        }

    }

    if (printed) {
        ShellLog_RedrawPrompt(pShell);
    }
}
