#pragma once

#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

bool Shell_Init(const char *pcHostName);

void Shell_SendChar(char ch);

/**
 * @brief Точка вывода wsh-shell.
 *
 * Эквивалентна printf() и отмечает задачу консоли живой для сторожевого таймера.
 */
int Shell_Printf(const char* pcFormat, ...);

void FreeRTOS_Shell_InitComponents(bool resources, bool tasks);

#ifdef __cplusplus
}
#endif
