#include "shell_cmd.h"

#include <stdbool.h>

#include "shell.h"

/**
 * @brief Читает значение опции в соответствующее поле аргумента.
 *
 * @return true, если значение получено или опция его не требует.
 */
static bool FetchOptValue(WshShellOption_Ctx_t* pOptCtx, ShellArg_t* pArg) {
    void* pValue                = NULL;
    WshShell_Size_t valueSize   = 0;

    switch (pOptCtx->Option->Type) {
        case WSH_SHELL_OPTION_STR:
            pValue    = pArg->Text;
            /* На один байт меньше буфера: WSH_SHELL_STRNCPY не дописывает нуль
             * сама, а последний байт Text уже обнулён при создании аргумента. */
            valueSize = SHELL_ARG_LEN - 1U;
            break;

        case WSH_SHELL_OPTION_INT:
            pValue    = &pArg->Int;
            valueSize = sizeof(pArg->Int);
            break;

        case WSH_SHELL_OPTION_FLOAT:
            pValue    = &pArg->Float;
            valueSize = sizeof(pArg->Float);
            break;

        default:
            /* Опция без параметра. */
            return true;
    }

    /* Наличие значения проверяется здесь, до вызова библиотеки: внутри
     * WshShellCmd_GetOptValue() отсутствующий аргумент приводит не к коду
     * ошибки, а к WSH_SHELL_ASSERT(false) - то есть к бесконечному циклу.
     * Забыть значение опции при наборе - обычная опечатка, и стоить она должна
     * строки с замечанием, а не остановки консоли. */
    if ((pOptCtx->TokenPos + 1U) >= pArg->Argc) {
        if (Shell_IsMachineMode()) {
            WSH_SHELL_PRINT("error=option_value_missing\r\n");
            WSH_SHELL_PRINT("error.option=%s\r\n", pOptCtx->Option->LongName);
        } else {
            WSH_SHELL_PRINT_ERR("Option '%s' requires a value\r\n", pOptCtx->Option->LongName);
        }
        return false;
    }

    if (WshShellCmd_GetOptValue(pOptCtx, pArg->Argc, pArg->Argv, valueSize, pValue) !=
        WSH_SHELL_RET_STATE_SUCCESS) {
        if (Shell_IsMachineMode()) {
            WSH_SHELL_PRINT("error=option_value_invalid\r\n");
            WSH_SHELL_PRINT("error.option=%s\r\n", pOptCtx->Option->LongName);
        } else {
            WSH_SHELL_PRINT_ERR("Option '%s' requires a value\r\n", pOptCtx->Option->LongName);
        }
        return false;
    }

    return true;
}

/** Ищет опцию по имени тем же правилом, что и разбор внутри библиотеки. */
static const WshShellOption_t* FindOpt(const WshShellCmd_t* pcCmd, const WshShell_Char_t* pcName) {
    const WshShell_Size_t len   = WSH_SHELL_STRLEN(pcName);
    const bool isShort          = (len == WSH_SHELL_OPTION_SHORT_NAME_LEN);
    const WshShell_Size_t cmpLen =
        isShort ? WSH_SHELL_OPTION_SHORT_NAME_LEN : WSH_SHELL_OPTION_LONG_NAME_LEN;

    for (const WshShellOption_t* pcOpt = pcCmd->Options; pcOpt->Type != WSH_SHELL_OPTION_END;
         pcOpt++) {
        if ((pcOpt->Type == WSH_SHELL_OPTION_NO) || (pcOpt->Type == WSH_SHELL_OPTION_WAITS_INPUT)) {
            continue;
        }

        const WshShell_Char_t* pcRef = isShort ? pcOpt->ShortName : pcOpt->LongName;

        if (WSH_SHELL_STRNCMP(pcRef, pcName, cmpLen) == 0) {
            return pcOpt;
        }
    }

    return NULL;
}

/**
 * @brief Отвергает опции, которых у команды нет.
 *
 * Неопознанный токен разбор библиотеки молча пропускает и в итоге вызывает
 * обработчик опции без параметра, так что `info --bogus` выглядел бы как
 * успешно выполненный `info`. Опечатка в имени опции должна быть видна, иначе
 * человек ждёт от команды одного, а получает другое.
 */
static bool CheckKnownOpts(const WshShellCmd_t* pcCmd, WshShell_Size_t argc,
                           const WshShell_Char_t* pArgv[]) {
    for (WshShell_Size_t i = 1; i < argc;) {
        const WshShell_Char_t* pcTok  = pArgv[i];
        const WshShellOption_t* pcOpt = FindOpt(pcCmd, pcTok);

        /* Значения опции пропускаются вместе с ней: значение вполне может
         * начинаться с минуса, и принимать его за опцию нельзя. */
        if (pcOpt != NULL) {
            i += pcOpt->ArgNum + 1U;
            continue;
        }

        if (pcTok[0] == '-') {
            if (Shell_IsMachineMode()) {
                WSH_SHELL_PRINT("error=unknown_option\r\n");
                WSH_SHELL_PRINT("error.option=%s\r\n", pcTok);
            } else {
                WSH_SHELL_PRINT_ERR("Unknown option '%s'; run '%s --help' for the list\r\n", pcTok,
                                    pcCmd->Name);
            }
            return false;
        }

        i++;
    }

    return true;
}

WSH_SHELL_RET_STATE_t Shell_RunCommand(const WshShellCmd_t* pcCmd, WshShell_Size_t argc,
                                       const WshShell_Char_t* pArgv[], void* pShellCtx,
                                       const ShellOptFn_t* pcOptFns) {
    if (!pcCmd || !pcOptFns || !pShellCtx || argc == 0 || !pArgv) {
        return WSH_SHELL_RET_STATE_ERROR;
    }

    if (!CheckKnownOpts(pcCmd, argc, pArgv)) {
        return WSH_SHELL_RET_STATE_ERR_PARAM;
    }

    WshShell_t* pShell = (WshShell_t*)pShellCtx;

    for (WshShell_Size_t tokenPos = 0; tokenPos < argc;) {
        WshShellOption_Ctx_t optCtx =
            WshShellCmd_ParseOpt(pcCmd, argc, pArgv, pShell->CurrUser->Rights, &tokenPos);

        /* Опция не опознана либо не по правам: сообщение уже напечатано разбором. */
        if (!optCtx.Option) {
            return WSH_SHELL_RET_STATE_ERR_EMPTY;
        }

        /* Справка одинакова у всех команд и дальше обработчиков не идёт. */
        if (optCtx.Option->Type == WSH_SHELL_OPTION_HELP) {
            WshShellCmd_PrintOptionsOverview(pcCmd);
            return WSH_SHELL_RET_STATE_SUCCESS;
        }

        ShellArg_t arg = {
            .Shell    = pShell,
            .Argc     = argc,
            .Argv     = pArgv,
            .ValuePos = optCtx.TokenPos + 1U,
        };

        if (!FetchOptValue(&optCtx, &arg)) {
            return WSH_SHELL_RET_STATE_ERR_PARAM;
        }

        /* Опция опознана по своему месту в таблице: ParseOpt() возвращает
         * указатель внутрь неё, а таблица обработчиков идёт тем же порядком. */
        const WshShell_Size_t optIdx = (WshShell_Size_t)(optCtx.Option - pcCmd->Options);
        const ShellOptFn_t optFn     = pcOptFns[optIdx];

        WSH_SHELL_ASSERT(optFn);
        if (!optFn) {
            return WSH_SHELL_RET_STATE_ERROR;
        }

        const WSH_SHELL_RET_STATE_t rs = optFn(&arg);
        if (rs != WSH_SHELL_RET_STATE_SUCCESS) {
            return rs;
        }
    }

    return WSH_SHELL_RET_STATE_SUCCESS;
}
