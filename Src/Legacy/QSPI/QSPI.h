#ifndef QSPI_IC_H
#define QSPI_IC_H

#include "stm32f7xx.h"
#include "stm32746g_discovery_qspi.h"

#include "uart_log.h"

#define QSPI_MEM __attribute__((section(".extflash_text"), aligned(4)))

typedef enum {
    QSPI_STATUS_OK,
    QSPI_STATUS_ERROR,
    QSPI_STATUS_BUSY,
    QSPI_STATUS_NOT_SUPPORTED = 4,
    QSPI_STATUS_SUSPENDED = 8
} QSPI_Status;

typedef struct {
    QSPI_HandleTypeDef *qspiHandle;
} QSPI_Driver;

void QSPI_Construct(QSPI_Driver *self, QSPI_HandleTypeDef *qspiHandle);
void QSPI_Init(QSPI_Driver *self);
void QSPI_GetStatus(QSPI_Driver *self);
void QSPI_GetInfo(const QSPI_Driver *self, QSPI_Info *info);
void QSPI_Reset(QSPI_Driver *self);
void QSPI_Read(QSPI_Driver *self);
void QSPI_Write(QSPI_Driver *self);

#endif /* QSPI_IC_H */
