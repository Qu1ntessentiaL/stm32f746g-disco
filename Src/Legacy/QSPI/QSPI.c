#include "QSPI.h"

void QSPI_Construct(QSPI_Driver *self, QSPI_HandleTypeDef *qspiHandle) {
    self->qspiHandle = qspiHandle;
}

void QSPI_Init(QSPI_Driver *self) {
    (void) self;
    BSP_QSPI_Init();
    BSP_QSPI_EnableMemoryMappedMode();
}

void QSPI_GetStatus(QSPI_Driver *self) {
    (void) self;
}

void QSPI_GetInfo(const QSPI_Driver *self, QSPI_Info *info) {
    (void) self;
    BSP_QSPI_GetInfo(info);
}

void QSPI_Reset(QSPI_Driver *self) {
    (void) self;
}

void QSPI_Read(QSPI_Driver *self) {
    (void) self;
    //HAL_QSPI_Transmit_DMA(self->qspiHandle, &data);
}

void QSPI_Write(QSPI_Driver *self) {
    (void) self;
}
