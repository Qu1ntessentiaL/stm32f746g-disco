#pragma once

/**
 * @file shell_log.h
 * @brief Журнал событий, выводимый в консоль поверх приглашения.
 *
 * Сообщение попадает в очередь из любой задачи, а печатает его задача консоли:
 * так вывод не перемешивается с набираемой командой и не блокирует того, кто
 * сообщение породил.
 *
 * У сообщения есть уровень и необязательный тег - имя модуля, который его
 * написал. И то, и другое можно отфильтровать во время работы командой `log`,
 * не пересобирая прошивку.
 *
 * Чтобы у сообщений файла появился тег, макрос SHELL_LOG_TAG определяется
 * @b до включения этого заголовка:
 * @code
 * #define SHELL_LOG_TAG "lcd"
 * #include "shell_log.h"
 *
 * SHELL_LOG_WARN("backlight PWM not started");
 * @endcode
 * Определение после включения даст ошибку о переопределении макроса - так
 * молча остаться без тега нельзя.
 */

#include <stdarg.h>
#include <stdbool.h>

#include "wsh_shell.h"

#ifdef __cplusplus
extern "C" {
#endif

/** Предел длины тега вместе с завершающим нулём. */
#define SHELL_LOG_TAG_LEN 12U

/** Предел текста сообщения вместе с завершающим нулём. */
#define SHELL_LOG_MESSAGE_LEN 160U

/** Тег сообщений файла. Переопределяется файлом до включения заголовка. */
#ifndef SHELL_LOG_TAG
#define SHELL_LOG_TAG NULL
#endif

typedef enum {
    SHELL_LOG_LEVEL_DEBUG = 0,
    SHELL_LOG_LEVEL_INFO,
    SHELL_LOG_LEVEL_WARN,
    SHELL_LOG_LEVEL_ERROR,
} ShellLog_Level_t;

bool Shell_LogInit(void);

void Shell_LogSetEnabled(bool enabled);
bool Shell_LogIsEnabled(void);

/** @brief Текущий порог: сообщения ниже него отбрасываются при записи. */
ShellLog_Level_t Shell_LogGetLevel(void);
void Shell_LogSetLevel(ShellLog_Level_t level);

/**
 * @brief Оставляет только сообщения, чей тег начинается с заданной строки.
 *
 * Пустая строка или NULL снимают фильтр. Фильтр не сохраняется между
 * запусками: он нужен на время разбирательства с одним модулем.
 */
void Shell_LogSetTagFilter(const char* pcPrefix);
const char* Shell_LogGetTagFilter(void);

/** @brief Имя уровня для вывода и разбора аргументов команды `log`. */
const char* Shell_LogLevelName(ShellLog_Level_t level);

/** @brief Разбирает имя уровня; возвращает false, если имя незнакомое. */
bool Shell_LogLevelParse(const char* pcName, ShellLog_Level_t* pLevel);

/**
 * @brief Ставит сообщение в очередь на вывод.
 *
 * @param[in] level Уровень; сообщения ниже порога отбрасываются.
 * @param[in] pcTag Имя модуля или NULL.
 *
 * @return false, если сообщение отброшено: вывод выключен, не прошло фильтр
 *         или очередь заполнена.
 */
bool Shell_LogWrite(ShellLog_Level_t level, const char* pcTag, const char* fmt, ...);
bool Shell_LogVWrite(ShellLog_Level_t level, const char* pcTag, const char* fmt, va_list args);

/**
 * @brief Куда складывать warn и error независимо от фильтра консоли.
 *
 * Фильтр `log` решает, что печатать. Карта должна хранить предупреждения,
 * даже если вывод в UART выключен. Колбэк только копирует строку: писать
 * на носитель отсюда нельзя, журнал зовут и до монтирования карты.
 */
typedef void (*ShellLog_KeepFn)(ShellLog_Level_t level, const char* tag, const char* text);
void Shell_LogSetKeep(ShellLog_KeepFn fn);

/** @brief Печатает накопленные сообщения и восстанавливает приглашение. */
void Shell_LogPump(WshShell_t* pShell);

/**
 * @brief Удаляет накопленные сообщения без печати.
 *
 * Машинный UART-протокол вызывает это вместо Shell_LogPump(): асинхронный
 * журнал нельзя примешивать к ответу на команду, иначе пропадает граница
 * транзакции и хост не может надёжно разобрать результат.
 */
void Shell_LogDiscard(void);

#define SHELL_LOG_DEBUG(_fmt_, ...) \
    Shell_LogWrite(SHELL_LOG_LEVEL_DEBUG, SHELL_LOG_TAG, (_fmt_), ##__VA_ARGS__)
#define SHELL_LOG_INFO(_fmt_, ...) \
    Shell_LogWrite(SHELL_LOG_LEVEL_INFO, SHELL_LOG_TAG, (_fmt_), ##__VA_ARGS__)
#define SHELL_LOG_WARN(_fmt_, ...) \
    Shell_LogWrite(SHELL_LOG_LEVEL_WARN, SHELL_LOG_TAG, (_fmt_), ##__VA_ARGS__)
#define SHELL_LOG_ERROR(_fmt_, ...) \
    Shell_LogWrite(SHELL_LOG_LEVEL_ERROR, SHELL_LOG_TAG, (_fmt_), ##__VA_ARGS__)

#ifdef __cplusplus
}
#endif
