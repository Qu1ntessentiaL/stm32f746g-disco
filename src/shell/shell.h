#pragma once

#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

bool Shell_Init(const char *pcHostName);

void Shell_SendChar(char ch);

/**
 * @brief Переключает UART между терминалом и машинным протоколом.
 *
 * Машинный режим не печатает введённые символы, приглашение и управляющие
 * последовательности VT100. Каждая команда завершается строкой
 * `response.status=<...>`. Обратное переключение выполняется строкой `human`.
 */
void Shell_SetMachineMode(bool enabled);

/** Переключает UART и при смене записывает `shell.machine` в EEPROM. */
void Shell_SelectMachineMode(bool enabled);

bool Shell_IsMachineMode(void);

/**
 * @brief Точка вывода wsh-shell.
 *
 * В терминальном режиме эквивалентна printf(). В машинном удаляет из формата
 * ANSI/VT100-последовательности, чтобы даже сообщения об ошибках библиотеки
 * оставались обычным текстом.
 */
int Shell_Printf(const char* pcFormat, ...);

void FreeRTOS_Shell_InitComponents(bool resources, bool tasks);

#ifdef __cplusplus
}
#endif
