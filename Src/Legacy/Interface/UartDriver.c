#include "UartDriver.h"

/*
 * Исходный C++ драйвер был шаблоном с виртуальными платформенными методами
 * и ссылался на отсутствующий RingBuffer.hpp. Здесь сохранена та же схема
 * работы с кольцевыми буферами на C.
 */

void UartDmaDriver_Construct(UartDmaDriver *self, UART_HandleTypeDef *huart) {
    RingBuffer_Init(&self->txBuffer, self->txStorage, UART_DMA_TX_BUF_SIZE);
    RingBuffer_Init(&self->rxBuffer, self->rxStorage, UART_DMA_RX_BUF_SIZE);
    self->huart = huart;
    self->txInProgress = false;
}

void UartDmaDriver_Init(UartDmaDriver *self) {
    HAL_UART_Receive_DMA(self->huart, self->rxStorage, UART_DMA_RX_BUF_SIZE);
}

bool UartDmaDriver_SendByte(UartDmaDriver *self, uint8_t byte) {
    if (RingBuffer_IsFull(&self->txBuffer)) {
        return false;
    }

    bool startTx = RingBuffer_IsEmpty(&self->txBuffer) && !self->txInProgress;
    RingBuffer_Push(&self->txBuffer, byte);

    if (startTx) {
        self->txInProgress = true;
        HAL_UART_Transmit_IT(self->huart, &byte, 1);
    }
    return true;
}

void UartDmaDriver_SendString(UartDmaDriver *self, const char *str) {
    while (*str) {
        UartDmaDriver_SendByte(self, (uint8_t) *str++);
    }
}

bool UartDmaDriver_ReceiveByte(UartDmaDriver *self, uint8_t *byte) {
    return RingBuffer_Pop(&self->rxBuffer, byte);
}

void UartDmaDriver_IrqHandler(UartDmaDriver *self) {
    (void) self;
}
