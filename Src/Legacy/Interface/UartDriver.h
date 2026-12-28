#ifndef UART_DRIVER_H
#define UART_DRIVER_H

#include <stdbool.h>
#include <stdint.h>

#include "stm32f7xx.h"
#include "RingBuffer.h"

#define UART_DMA_TX_BUF_SIZE 256
#define UART_DMA_RX_BUF_SIZE 256

/**
 * @brief Драйвер UART с кольцевыми буферами
 */
typedef struct {
    RingBuffer txBuffer;
    RingBuffer rxBuffer;
    uint8_t txStorage[UART_DMA_TX_BUF_SIZE];
    uint8_t rxStorage[UART_DMA_RX_BUF_SIZE];
    UART_HandleTypeDef *huart;
    bool txInProgress;
} UartDmaDriver;

void UartDmaDriver_Construct(UartDmaDriver *self, UART_HandleTypeDef *huart);
void UartDmaDriver_Init(UartDmaDriver *self);
bool UartDmaDriver_SendByte(UartDmaDriver *self, uint8_t byte);
void UartDmaDriver_SendString(UartDmaDriver *self, const char *str);
bool UartDmaDriver_ReceiveByte(UartDmaDriver *self, uint8_t *byte);
void UartDmaDriver_IrqHandler(UartDmaDriver *self);

#endif /* UART_DRIVER_H */
