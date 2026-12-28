#pragma once

/**
 * @file shell_cmd.h
 * @brief Каркас для описания команд консоли.
 *
 * Всё, что нужно файлу команды: описать перечень опций, написать по функции на
 * опцию и поставить одну строку SHELL_COMMAND(). Разбор командной строки,
 * получение значений опций, вывод справки и запись в реестр команд общие для
 * всех и живут здесь, а не копируются в каждый файл.
 *
 * Пример:
 * @code
 * static WSH_SHELL_RET_STATE_t Show(const ShellArg_t *pcArg) {
 *     (void)pcArg;
 *     WSH_SHELL_PRINT_INFO("state\r\n");
 *     return WSH_SHELL_RET_STATE_SUCCESS;
 * }
 *
 * static WSH_SHELL_RET_STATE_t SetLevel(const ShellArg_t *pcArg) {
 *     WSH_SHELL_PRINT_INFO("level %s\r\n", pcArg->Text);
 *     return WSH_SHELL_RET_STATE_SUCCESS;
 * }
 *
 * #define CMD_DEMO_OPTS(X)                                                    \
 *     X(WSH_SHELL_OPT_NO(WSH_SHELL_OPT_ACCESS_READ, "Показать состояние"),    \
 *       Show)                                                                 \
 *     X(WSH_SHELL_OPT_STR(WSH_SHELL_OPT_ACCESS_WRITE, "-l", "--level",        \
 *                         "Задать уровень"),                                  \
 *       SetLevel)
 *
 * SHELL_COMMAND(demo, WSH_SHELL_CMD_GROUP_USER, "Демонстрация", CMD_DEMO_OPTS)
 * @endcode
 */

#include <assert.h>
#include <stdint.h>

#include "mem_sections.h"
#include "wsh_shell.h"

#ifdef __cplusplus
extern "C" {
#endif

/** Предел длины строкового значения опции вместе с завершающим нулём. */
#define SHELL_ARG_LEN 96U

/**
 * @brief Разобранный аргумент опции, который получает её обработчик.
 *
 * Заполнено только поле, соответствующее типу опции: у WSH_SHELL_OPT_STR это
 * Text, у WSH_SHELL_OPT_INT - Int, у WSH_SHELL_OPT_FLOAT - Float. У опций без
 * параметра Text - пустая строка, а числовые поля нулевые.
 */
typedef struct {
    char Text[SHELL_ARG_LEN]; /**< Значение строковой опции. */
    int32_t Int;              /**< Значение целочисленной опции. */
    float Float;              /**< Значение опции с плавающей точкой. */

    WshShell_t* Shell; /**< Консоль, из которой пришла команда. */

    /** Разобранная командная строка целиком: нужна опциям, которые читают
     *  больше одного аргумента (WSH_SHELL_OPT_MULTI_ARG). Argv[ValuePos] -
     *  первый аргумент текущей опции, если он есть. */
    WshShell_Size_t Argc;
    const WshShell_Char_t** Argv;
    WshShell_Size_t ValuePos;
} ShellArg_t;

/** Обработчик одной опции команды. */
typedef WSH_SHELL_RET_STATE_t (*ShellOptFn_t)(const ShellArg_t* pcArg);

/**
 * @brief Перебирает опции в командной строке и вызывает их обработчики.
 *
 * Напрямую не вызывается: подставляется макросом SHELL_COMMAND(). Обход
 * прекращается на первой опции, чей обработчик вернул не SUCCESS, - иначе
 * команда вида `cfg -s a=1 -s b=2` продолжила бы работу после ошибки в первом
 * присваивании.
 *
 * @param[in] pcCmd     Описание команды.
 * @param[in] argc      Число токенов в командной строке, включая имя команды.
 * @param[in] pArgv     Токены командной строки.
 * @param[in] pShellCtx Экземпляр консоли (WshShell_t*).
 * @param[in] pcOptFns  Обработчики опций в порядке таблицы опций команды.
 */
WSH_SHELL_RET_STATE_t Shell_RunCommand(const WshShellCmd_t* pcCmd, WshShell_Size_t argc,
                                       const WshShell_Char_t* pArgv[], void* pShellCtx,
                                       const ShellOptFn_t* pcOptFns);

/** Строка таблицы опций, разворачиваемая из перечня опций команды. */
#define SHELL_OPT_DESCR_ROW(opt, fn) {0, opt},

/** Строка таблицы обработчиков, разворачиваемая из того же перечня. */
#define SHELL_OPT_FN_ROW(opt, fn) (fn),

/**
 * @brief Описывает команду консоли и вносит её в реестр.
 *
 * @param cmd      Имя команды; оно же используется как идентификатор, поэтому
 *                 должно быть допустимым именем в C (`tasks`, `cfg`, `mem`).
 * @param groups   Маска групп WSH_SHELL_CMD_GROUP_*.
 * @param descr    Однострочное описание для `help`.
 * @param OPT_LIST Перечень опций: макрос от одного параметра X, раскрывающийся
 *                 в строки `X(<макрос опции>, <обработчик>)`. Опция `--help`
 *                 добавляется сама и обрабатывается Shell_RunCommand().
 */
#define SHELL_COMMAND(cmd, groups, descr, OPT_LIST)                                             \
    static const WshShellOption_t shell_opt_tab_##cmd[] = {                                     \
        {0, WSH_SHELL_OPT_HELP()},                                                              \
        OPT_LIST(SHELL_OPT_DESCR_ROW){0, WSH_SHELL_OPT_END()},                                  \
    };                                                                                          \
                                                                                                \
    static const ShellOptFn_t shell_opt_fn_##cmd[] = {                                          \
        NULL, /* --help разбирает Shell_RunCommand() */                                         \
        OPT_LIST(SHELL_OPT_FN_ROW)};                                                            \
                                                                                                \
    static_assert(WSH_SHELL_ARR_LEN(shell_opt_tab_##cmd) ==                                     \
                      WSH_SHELL_ARR_LEN(shell_opt_fn_##cmd) + 1U,                               \
                  "Каждой опции команды нужен ровно один обработчик");                          \
                                                                                                \
    static WSH_SHELL_RET_STATE_t shell_run_##cmd(const WshShellCmd_t* pcCmd,                    \
                                                 WshShell_Size_t argc,                          \
                                                 const WshShell_Char_t* pArgv[],                \
                                                 void* pShellCtx) {                             \
        return Shell_RunCommand(pcCmd, argc, pArgv, pShellCtx, shell_opt_fn_##cmd);             \
    }                                                                                           \
                                                                                                \
    /* Поля перечислены по порядку: designated initializers в C++17 - расширение. */            \
    static const WshShellCmd_t shell_cmd_##cmd = {                                              \
        #cmd,                                                                                   \
        (descr),                                                                                \
        (groups),                                                                               \
        shell_opt_tab_##cmd,                                                                    \
        WSH_SHELL_ARR_LEN(shell_opt_tab_##cmd),                                                 \
        shell_run_##cmd,                                                                        \
    };                                                                                          \
                                                                                                \
    static const WshShellCmd_t* const shell_cmd_entry_##cmd SHELL_CMD_ENTRY = &shell_cmd_##cmd

#ifdef __cplusplus
}
#endif
