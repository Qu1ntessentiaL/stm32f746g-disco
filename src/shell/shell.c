#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#include "error_handler.h"
#include "event_log.h"
#include "fault_record.h"
#include "freertos_defs.h"
#include "mem_sections.h"
#include "settings.h"
#include "shell.h"
#include "shell_commands.h"
#include "shell_log.h"
#include "shell_uptime.h"
#include "uart_dma_stdio.h"
#include "watchdog.h"
#include "wsh_shell.h"

/* Автовыход по простою выключен по умолчанию: на столе он мешает больше, чем
 * защищает - консоль запирается посреди разбирательства, - а там, где он нужен,
 * его включают параметром и он переживает перезагрузку. */
SETTING_U32(Setting_ShellAutoExitSec, "shell.autoexit",
            "Log out after idle, s (0 keeps the session)", 0, 0, 86400);

#if defined(DEBUG_ENABLE) && (DEBUG_ENABLE == 1)
#define SHELL_MACHINE_DEFAULT true
#else
#define SHELL_MACHINE_DEFAULT false
#endif

static void Shell_ApplyMachineSetting(void);
static void Shell_PrintMachinePreamble(void);

/* Предпочитаемый UART после входа. machine/human пишут его в EEPROM сразу:
 * это конфигурация самой консоли, а не параметр, который ждут cfg --save. */
SETTING_BOOL_APPLY(Setting_ShellMachine, "shell.machine",
                   "UART machine protocol after login", SHELL_MACHINE_DEFAULT,
                   Shell_ApplyMachineSetting);

/* Как часто задача консоли просыпается, когда ничего не происходит. Нажатия
 * будят её прерыванием приёма, поэтому на скорость набора это не влияет: за
 * это время лишь обновляется время работы в приглашении и выводятся сообщения
 * журнала, накопившиеся от других задач. */
#define SHELL_IDLE_WAIT_MS 200U

/* shell task stack size */
#define SHELL_TASK_STACK (15 * configMINIMAL_STACK_SIZE)
/* shell task priority */
#define SHELL_TASK_PRIORITY (tskIDLE_PRIORITY + 1)

static WshShell_t Shell;
static TaskHandle_t ShellProcess_Handle;
static TimerHandle_t ShellExit_Timer;
static StaticTask_t ShellProcess_Tcb;
static StackType_t ShellProcess_Stack[SHELL_TASK_STACK] DTCM_BSS;
static StaticTimer_t ShellExit_TimerBuffer;

/** Машинный режим обходит редактор строки wsh-shell: символы складываются в
 * простой буфер без echo, а готовая строка передаётся обработчику команды
 * напрямую. Поэтому библиотека не успевает напечатать ни VT100, ни PS1. */
static bool Shell_MachineMode;
static bool Shell_Ready;
static bool Shell_OutputSuppressed;
static char Shell_MachineLine[WSH_SHELL_INTR_BUFF_LEN];
static WshShell_Size_t Shell_MachineLineLen;
static bool Shell_MachineLineOverflow;
static char Shell_HumanPs1[WSH_SHELL_PS1_MAX_LEN];

static volatile bool Shell_DeauthPending = false;
static const WshShell_Char_t* volatile Shell_DeauthReason = (const WshShell_Char_t*)"autoexit";

static const WshShellUser_t Shell_UserTable[] = {
    {
        .Login = "admin",
        .Salt = "a0523cb065ee08c1",
        .Hash = "0632cee0", //1234
        .Groups = WSH_SHELL_CMD_GROUP_ALL,
        .Rights = WSH_SHELL_OPT_ACCESS_ADMIN,
    },
    {
        .Login = "user",
        .Salt = "aa89fee902ab12e4",
        .Hash = "ff69cdab", //qwer
        .Groups = WSH_SHELL_CMD_GROUP_USER,
        .Rights = WSH_SHELL_OPT_ACCESS_ANY,
    },
};

static SHELL_HISTORY WshShellHistory_t Shell_HistoryStorage;

bool Shell_IsMachineMode(void) {
    return Shell_MachineMode;
}

static void Shell_PrintMachinePreamble(void) {
    WSH_SHELL_PRINT("machine=on\r\n");
    WSH_SHELL_PRINT("protocol=kv1\r\n");
    WSH_SHELL_PRINT("terminator=response.status\r\n");
}

static void Shell_EnterMachineSession(void) {
    if (Shell.CurrUser == NULL) {
        return;
    }

    if (!Shell_MachineMode) {
        Shell_SetMachineMode(true);
    }
    Shell_PrintMachinePreamble();
}

static void Shell_ApplyMachineSetting(void) {
    /* Settings_Init() читает EEPROM до создания консоли. Переключать UART
     * там нельзя: PS1 ещё не существует. */
    if (!Shell_Ready) {
        return;
    }

    if (Setting_ShellMachine) {
        Shell_EnterMachineSession();
        return;
    }

    if (Shell_MachineMode) {
        Shell_SetMachineMode(false);
        WSH_SHELL_PRINT("%s", Shell.PS1);
    }
}

static void Shell_RememberMachineMode(bool enabled) {
    const bool persist = (Setting_ShellMachine != enabled);

    Setting_ShellMachine = enabled;
    if (enabled) {
        Shell_EnterMachineSession();
    } else if (Shell_MachineMode) {
        Shell_SetMachineMode(false);
    }

    if (!persist) {
        return;
    }

    const SettingsStatus_t status = Settings_Save();
    if (status == SETTINGS_OK) {
        return;
    }

    if (Shell_MachineMode) {
        WSH_SHELL_PRINT("warning=eeprom_save_failed\r\n");
        WSH_SHELL_PRINT("warning.detail=%s\r\n", Settings_StatusName(status));
    } else {
        WSH_SHELL_PRINT_ERR("UART mode changed, EEPROM save failed: %s\r\n",
                            Settings_StatusName(status));
    }
}

void Shell_SelectMachineMode(bool enabled) {
    Shell_RememberMachineMode(enabled);
}

void Shell_SetMachineMode(bool enabled) {
    if (enabled == Shell_MachineMode) {
        return;
    }

    if (enabled) {
        /* WshShell_InsertChar() печатает PS1 после возврата обработчика
         * `machine`. Пустой PS1 превращает этот последний терминальный prompt
         * в пустую строку; дальше ввод уже разбирается здесь. */
        strncpy(Shell_HumanPs1, Shell.PS1, sizeof(Shell_HumanPs1) - 1U);
        Shell_HumanPs1[sizeof(Shell_HumanPs1) - 1U] = '\0';
        Shell.PS1[0] = '\0';
        Shell_MachineLineLen = 0;
        Shell_MachineLineOverflow = false;
    } else {
        strncpy(Shell.PS1, Shell_HumanPs1, sizeof(Shell.PS1) - 1U);
        Shell.PS1[sizeof(Shell.PS1) - 1U] = '\0';
    }

    Shell_MachineMode = enabled;
}

/**
 * Удаляет CSI/VT100 из строки формата. Аргументы форматирования трогать не
 * требуется: в машинном пути приглашение и журнал не печатаются, а команды
 * передают управляющие последовательности именно литералами из макросов
 * WSH_SHELL_PRINT_*.
 */
int Shell_Printf(const char* pcFormat, ...) {
    /* Длинная команда живёт в этой задаче. Пока она печатает, она жива:
     * иначе копирование файла выглядело бы молчанием консоли. */
    Watchdog_Kick(WATCHDOG_SHELL);

    if (Shell_OutputSuppressed) {
        return 0;
    }

    char plain[512];
    const char* pcUse = pcFormat;

    if (Shell_MachineMode && pcFormat != NULL) {
        size_t out = 0;

        for (size_t in = 0; pcFormat[in] != '\0' && out + 1U < sizeof(plain);) {
            if ((unsigned char)pcFormat[in] != 0x1BU) {
                plain[out++] = pcFormat[in++];
                continue;
            }

            in++;
            if (pcFormat[in] == '[') {
                in++;
                while (pcFormat[in] != '\0') {
                    const unsigned char ch = (unsigned char)pcFormat[in++];
                    if (ch >= 0x40U && ch <= 0x7EU) {
                        break;
                    }
                }
            } else if (pcFormat[in] != '\0') {
                in++;
            }
        }

        plain[out] = '\0';
        pcUse = plain;
    }

    va_list args;
    va_start(args, pcFormat);
    const int written = vprintf(pcUse, args);
    va_end(args);

    return written;
}

static WshShellHistory_t Shell_HistoryRead(void) {
    return Shell_HistoryStorage;
}

static void Shell_HistoryWrite(WshShellHistory_t history) {
    memcpy((void *) &Shell_HistoryStorage, (void *) &history, sizeof(WshShellHistory_t));
}

/** Заводит отсчёт простоя заново либо снимает его, если он выключен. */
static void Shell_ArmAutoExit(void) {
    if (Setting_ShellAutoExitSec == 0U) {
        xTimerStop(ShellExit_Timer, 0);
        return;
    }

    /* Смена периода заодно запускает таймер, поэтому отдельный старт не нужен. */
    xTimerChangePeriod(ShellExit_Timer, pdMS_TO_TICKS(Setting_ShellAutoExitSec * 1000U), 0);
}

static void Shell_AuthClbk(void *pCtx) {
    (void) (pCtx);

    Shell_ArmAutoExit();
}

static void Shell_DeAuthClbk(void *pCtx) {
    (void) (pCtx);

    xTimerStop(ShellExit_Timer, 0);
}

static void Shell_SymInClbk(void *pCtx) {
    (void) (pCtx);

    if (WshShell_IsAuth(&Shell)) {
        Shell_ArmAutoExit();
    }
}

/**
 * @brief Пересобирает приглашение, если написанное в нём изменилось.
 *
 * В приглашении есть время работы, поэтому оно меняется раз в секунду. Сборка
 * строки стоит двух snprintf, и раньше они выполнялись на каждом проходе цикла
 * консоли - тысячу раз в секунду, чтобы получить ту же строку.
 */
static void Shell_UpdatePrompt(void) {
    if (!WshShell_IsAuth(&Shell)) {
        return;
    }

    static uint32_t last_second = UINT32_MAX;
    static const WshShellUser_t *pcLastUser = NULL;
    static char last_interact[WSH_SHELL_CMD_NAME_LEN] = {0};

    const uint32_t second = Shell_UptimeMs() / 1000U;
    const char *pcInteract =
        (Shell.Interact.Handler != NULL) ? Shell.Interact.CmdName : "";

    if (second == last_second && pcLastUser == Shell.CurrUser &&
        strncmp(last_interact, pcInteract, sizeof(last_interact)) == 0) {
        return;
    }

    last_second = second;
    pcLastUser = Shell.CurrUser;
    strncpy(last_interact, pcInteract, sizeof(last_interact) - 1U);

    char uptime[24] = {0};
    Shell_UptimeFormat(uptime, sizeof(uptime), false);

    const char* inter_cmd = "";
    char inter_buff[64] = {0};
    if (Shell.Interact.Handler != NULL && Shell.Interact.CmdName[0] != '\0') {
        snprintf(inter_buff, sizeof(inter_buff),
                 WSH_SHELL_COLOR_WHITE " (" WSH_SHELL_COLOR_GREEN "%.16s" WSH_SHELL_COLOR_WHITE ")",
                 Shell.Interact.CmdName);
        inter_cmd = inter_buff;
    }

    snprintf(Shell.PS1, sizeof(Shell.PS1),
             WSH_SHELL_ESC_RESET_STYLE WSH_SHELL_ECS_SET_MODE_BOLD
             WSH_SHELL_COLOR_YELLOW "[%s] "
             WSH_SHELL_COLOR_CYAN "%s"
             WSH_SHELL_COLOR_WHITE "@"
             WSH_SHELL_COLOR_PURPLE "%s"
             "%.32s"
             WSH_SHELL_COLOR_WHITE " > "
             WSH_SHELL_ESC_RESET_STYLE,
             uptime,
             Shell.CurrUser->Login,
             Shell.DeviceName,
             inter_cmd);
}

static WshShellExtCallbacks_t Shell_Callbacks = {
    .Auth = Shell_AuthClbk,
    .DeAuth = Shell_DeAuthClbk,
    .SymbolIn = Shell_SymInClbk,
};

bool Shell_Init(const char *pcHostName) {
    if (WshShell_Init(&Shell, pcHostName, NULL, &Shell_Callbacks) != WSH_SHELL_RET_STATE_SUCCESS) {
        return false;
    }

    if (WshShellUser_Attach(&(Shell.Users), Shell_UserTable, WSH_SHELL_ARR_LEN(Shell_UserTable),
                            NULL) != WSH_SHELL_RET_STATE_SUCCESS) {
        return false;
    }

    WshShellHistory_Init(&Shell.HistoryIO, Shell_HistoryRead, Shell_HistoryWrite);

    if (!Shell_Commands_Init(&Shell))
        return false;

    // WshShell_Auth(&Shell, "admin", "1234"); // For quick auth

    return true;
}

void Shell_SendChar(char ch) {
    WshShell_InsertChar(&Shell, ch);
}

/** Выполняет одну строку машинного протокола от имени уже вошедшего
 * пользователя. Последняя строка ответа - стабильный маркер завершения,
 * поэтому хосту не нужны таймауты и поиск приглашения. */
static void Shell_MachineExecute(char* pLine) {
    WshShell_Size_t argc = 0;
    const WshShell_Char_t* argv[WSH_SHELL_CMD_ARGS_MAX_NUM] = {0};

    WshShellStr_ParseToArgcArgv(pLine, &argc, argv, WSH_SHELL_CMD_ARGS_MAX_NUM);
    if (argc == 0U) {
        return;
    }

    WSH_SHELL_PRINT("response.command=%s\r\n", argv[0]);

    if ((strcmp(argv[0], "human") == 0) || (strcmp(argv[0], "exit") == 0)) {
        WSH_SHELL_PRINT("machine=off\r\n");
        WSH_SHELL_PRINT("response.status=ok\r\n");
        Shell_SelectMachineMode(false);
        WSH_SHELL_PRINT("%s", Shell.PS1);
        return;
    }

    const WshShellCmd_t* pcCmd = WshShellCmd_SearchCmd(&Shell.Commands, argv[0]);
    WSH_SHELL_RET_STATE_t status = WSH_SHELL_RET_STATE_ERR_EMPTY;

    if (pcCmd == NULL) {
        WSH_SHELL_PRINT("error=command_not_found\r\n");
    } else if ((Shell.CurrUser == NULL) || ((Shell.CurrUser->Groups & pcCmd->Groups) == 0U)) {
        WSH_SHELL_PRINT("error=access_denied\r\n");
    } else {
        status = pcCmd->Handler(pcCmd, argc, argv, &Shell);
    }

    if (status == WSH_SHELL_RET_STATE_SUCCESS) {
        WSH_SHELL_PRINT("response.status=ok\r\n");
    } else {
        WSH_SHELL_PRINT("response.error=%s\r\n", WshShell_GetRetStateStr(status));
        WSH_SHELL_PRINT("response.status=error\r\n");
    }
}

static void Shell_MachineInsertChar(char ch) {
    static char previous = '\0';

    if (((ch == '\n') || (ch == '\r')) && (previous == '\r') && (ch == '\n')) {
        previous = ch;
        return;
    }

    if ((ch == '\n') || (ch == '\r')) {
        if (Shell_MachineLineOverflow) {
            WSH_SHELL_PRINT("response.command=?\r\n");
            WSH_SHELL_PRINT("error=line_too_long\r\n");
            WSH_SHELL_PRINT("response.error=ERR_OVERFLOW\r\n");
            WSH_SHELL_PRINT("response.status=error\r\n");
        } else {
            Shell_MachineLine[Shell_MachineLineLen] = '\0';
            Shell_MachineExecute(Shell_MachineLine);
        }

        Shell_MachineLineLen = 0;
        Shell_MachineLineOverflow = false;
        previous = ch;
        return;
    }

    if ((ch == '\b') || ((unsigned char)ch == 0x7FU)) {
        if (Shell_MachineLineLen > 0U) {
            Shell_MachineLineLen--;
        }
        previous = ch;
        return;
    }

    if ((unsigned char)ch >= 0x20U && (unsigned char)ch <= 0x7EU) {
        if (Shell_MachineLineLen + 1U < sizeof(Shell_MachineLine)) {
            Shell_MachineLine[Shell_MachineLineLen++] = ch;
        } else {
            Shell_MachineLineOverflow = true;
        }
    }

    previous = ch;
}

void Shell_AssertCalled(const char* pcFile, int line) {
    taskDISABLE_INTERRUPTS();

    /* Номер строки едет в R0: отдельного поля под него в записи нет, а кадра
     * исключения у программного отказа не бывает. */
    const FaultFrame_t frame = {.R0 = (uint32_t)line};

    FaultRecord_Halt(FAULT_REASON_ASSERT, &frame, pcFile);
}

static void vTask_Shell_Process(void *pvParameters) {
    (void)pvParameters;

    vTaskDelay(500);

#if defined(DEBUG_ENABLE) && (DEBUG_ENABLE == 1)
    /* В Debug вход выполняется сам. Баннер прячется только если выбран
     * машинный UART: иначе после `human` оператор должен увидеть обычный
     * терминал, а не тишину. */
    if (Setting_ShellMachine) {
        Shell_OutputSuppressed = true;
    }
#endif

    if (!Shell_Init("stm32f746g-disco"))
        Error_Handler();

    Shell_Ready = true;

#if defined(DEBUG_ENABLE) && (DEBUG_ENABLE == 1)
    if (!WshShell_Auth(&Shell, "admin", "1234")) {
        Error_Handler();
    }

    Shell_OutputSuppressed = false;
    if (Setting_ShellMachine) {
        Shell_EnterMachineSession();
    }
#endif

    for (;;) {
        Watchdog_Kick(WATCHDOG_SHELL);
        EventLog_Flush();

        if (Shell_DeauthPending) {
            const WshShell_Char_t* reason =
                Shell_DeauthReason ? Shell_DeauthReason : (const WshShell_Char_t*)"autoexit";
            Shell_DeauthPending = false;
            WshShell_DeAuth(&Shell, reason);
        }

        /* Release входит интерактивно. После успешного логина сразу уходим в
         * сохранённый машинный UART, не дожидаясь повторной команды machine. */
        if (!Shell_MachineMode && Setting_ShellMachine && (Shell.CurrUser != NULL)) {
            Shell_EnterMachineSession();
        }

        if (Shell_MachineMode) {
            /* Асинхронные строки разрушили бы границы ответа. Сообщения,
             * возникшие во время машинной сессии, удаляются, а не копятся для
             * внезапного потока после возврата в терминал. */
            Shell_LogDiscard();
        } else {
            Shell_UpdatePrompt();
            Shell_LogPump(&Shell);
        }

        /* Приглашение обновляется до подачи символа: если это перевод строки,
         * команда выполнится и консоль напечатает приглашение сама - к тому
         * моменту оно должно быть готовым. */
        char ch = 0;
        if (UartDmaStdio_WaitChar(&ch, SHELL_IDLE_WAIT_MS)) {
            if (Shell_MachineMode) {
                Shell_MachineInsertChar(ch);
            } else {
                Shell_UpdatePrompt();
                Shell_SendChar(ch);
            }
        }
    }
}

static void ShellRoot_ResetTimerClbk(TimerHandle_t xTimer) {
    // Timer callback runs in FreeRTOS Timer Service Task context.
    // Do not call into wsh-shell here (it's not thread-safe and may print/write history).
    Shell_DeauthReason = (const WshShell_Char_t*)pcTimerGetName(xTimer);
    Shell_DeauthPending = true;
}

void FreeRTOS_Shell_InitComponents(bool resources, bool tasks) {
    if (resources) {
        if (!Shell_LogInit()) {
            Error_Handler();
        }

        /* Раньше сообщений старта: они пишутся до задачи консоли и должны
         * попасть в кольцо, которое она потом выгрузит на карту. */
        Shell_LogSetKeep(EventLog_Push);

        /* Настоящий период выставит Shell_ArmAutoExit() при входе в консоль;
         * здесь важно лишь, чтобы он был не нулевым. */
        ShellExit_Timer = xTimerCreateStatic("tim-shell-autoexit",
                                             1,
                                             pdFALSE,
                                             NULL,
                                             ShellRoot_ResetTimerClbk,
                                             &ShellExit_TimerBuffer);

        if (ShellExit_Timer == NULL) {
            Error_Handler();
        }
    }

    if (tasks) {
        ShellProcess_Handle = xTaskCreateStatic(vTask_Shell_Process,
                                                "shell-interface",
                                                SHELL_TASK_STACK,
                                                NULL,
                                                SHELL_TASK_PRIORITY,
                                                ShellProcess_Stack,
                                                &ShellProcess_Tcb);

        if (ShellProcess_Handle == NULL) {
            Error_Handler();
        }
    }
}
