#pragma once

#include <stdbool.h>
#include <stdint.h>

void UartDmaStdio_Init(void);
int UartDmaStdio_Read(char *ptr, int len);
int UartDmaStdio_TryRead(char *ptr, int len);
int UartDmaStdio_WaitRead(char *ptr, int len, uint32_t timeoutMs);
int UartDmaStdio_Write(const char *ptr, int len);
bool UartDmaStdio_TryGetChar(char *out);
bool UartDmaStdio_WaitChar(char *out, uint32_t timeoutMs);
