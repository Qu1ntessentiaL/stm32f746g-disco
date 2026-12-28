/**
 * USART1 VCP console for STM32F746G-DISCO: PA9 TX, PB7 RX.
 * RX: DMA2 Stream5 Channel 4 circular. TX: DMA2 Stream7 Channel 4.
 */

#include "uart_dma_stdio.h"

#include <stddef.h>
#include <string.h>

#include "FreeRTOS.h"
#include "semphr.h"
#include "task.h"
#include "mem_sections.h"
#include "stm32f7xx_hal.h"
#include "stm32f746xx.h"

#define kCacheLineSize 32U
#define kRxDmaBufferSize 256U
#define kTxRingBufferSize 2048U
#define kUsartBaudRate 115200U
#define kTxWaitTimeoutTicks (pdMS_TO_TICKS(100))

static uint8_t g_rxDmaBuffer[kRxDmaBufferSize] DMA_BUFFER;
static uint8_t g_txRingBuffer[kTxRingBufferSize] DMA_BUFFER;

static volatile size_t g_rxReadIndex = 0;
static volatile size_t g_txHeadIndex = 0;
static volatile size_t g_txTailIndex = 0;
static volatile size_t g_txDmaLength = 0;
static volatile bool g_txDmaActive = false;

static StaticSemaphore_t g_rxSemBuffer;
static StaticSemaphore_t g_txSemBuffer;
static SemaphoreHandle_t g_rxSem = NULL;
static SemaphoreHandle_t g_txSem = NULL;

#define kDmaRxClearFlags (DMA_HIFCR_CFEIF5 | DMA_HIFCR_CDMEIF5 | DMA_HIFCR_CTEIF5 | DMA_HIFCR_CHTIF5 | DMA_HIFCR_CTCIF5)
#define kDmaTxClearFlags (DMA_HIFCR_CFEIF7 | DMA_HIFCR_CDMEIF7 | DMA_HIFCR_CTEIF7 | DMA_HIFCR_CHTIF7 | DMA_HIFCR_CTCIF7)

static uint32_t IrqLock(void) {
    const uint32_t primask = __get_PRIMASK();
    __disable_irq();
    return primask;
}

static void IrqUnlock(uint32_t primask) {
    if ((primask & 1U) == 0U) {
        __enable_irq();
    }
}

static __attribute__((noreturn)) void FailFast(void) {
    __disable_irq();
    while (true) {
        __NOP();
    }
}

static bool SchedulerRunning(void) {
    return xTaskGetSchedulerState() != taskSCHEDULER_NOT_STARTED;
}

static void WaitForEvent(SemaphoreHandle_t sem, TickType_t timeout) {
    if (SchedulerRunning() && (sem != NULL)) {
        (void)xSemaphoreTake(sem, timeout);
    } else {
        __WFI();
    }
}

static void SignalFromIsr(SemaphoreHandle_t sem) {
    if (sem == NULL) {
        return;
    }
    BaseType_t woken = pdFALSE;
    (void)xSemaphoreGiveFromISR(sem, &woken);
    portYIELD_FROM_ISR(woken);
}

static void CleanDCacheByAddr(const void *addr, size_t size) {
    if (size == 0U) {
        return;
    }
    const uintptr_t start = (uintptr_t)addr & ~((uintptr_t)kCacheLineSize - 1U);
    const uintptr_t end = ((uintptr_t)addr + size + kCacheLineSize - 1U) & ~((uintptr_t)kCacheLineSize - 1U);
    SCB_CleanDCache_by_Addr((uint32_t *)start, (int32_t)(end - start));
    __DSB();
}

static void InvalidateDCacheByAddr(const void *addr, size_t size) {
    if (size == 0U) {
        return;
    }
    const uintptr_t start = (uintptr_t)addr & ~((uintptr_t)kCacheLineSize - 1U);
    const uintptr_t end = ((uintptr_t)addr + size + kCacheLineSize - 1U) & ~((uintptr_t)kCacheLineSize - 1U);
    SCB_InvalidateDCache_by_Addr((uint32_t *)start, (int32_t)(end - start));
    __DSB();
}

static void WaitForDmaStreamDisabled(DMA_Stream_TypeDef *stream) {
    while ((stream->CR & DMA_SxCR_EN) != 0U) {
    }
}

static uint32_t GetPclk2Frequency(void) {
    static const uint8_t kApbShiftTable[8] = {0, 0, 0, 0, 1, 2, 3, 4};
    const uint32_t ppre2 = (RCC->CFGR & RCC_CFGR_PPRE2) >> RCC_CFGR_PPRE2_Pos;
    return HAL_RCC_GetHCLKFreq() >> kApbShiftTable[ppre2];
}

static void ConfigureGpio(void) {
    RCC->AHB1ENR |= RCC_AHB1ENR_GPIOAEN | RCC_AHB1ENR_GPIOBEN;
    (void)RCC->AHB1ENR;

    GPIOA->MODER = (GPIOA->MODER & ~GPIO_MODER_MODER9) | (0x2UL << GPIO_MODER_MODER9_Pos);
    GPIOA->OTYPER &= ~GPIO_OTYPER_OT9;
    GPIOA->OSPEEDR = (GPIOA->OSPEEDR & ~GPIO_OSPEEDR_OSPEEDR9) | (0x2UL << GPIO_OSPEEDR_OSPEEDR9_Pos);
    GPIOA->PUPDR &= ~GPIO_PUPDR_PUPDR9;
    GPIOA->AFR[1] = (GPIOA->AFR[1] & ~GPIO_AFRH_AFRH1) | (0x7UL << GPIO_AFRH_AFRH1_Pos);

    GPIOB->MODER = (GPIOB->MODER & ~GPIO_MODER_MODER7) | (0x2UL << GPIO_MODER_MODER7_Pos);
    GPIOB->OTYPER &= ~GPIO_OTYPER_OT7;
    GPIOB->OSPEEDR = (GPIOB->OSPEEDR & ~GPIO_OSPEEDR_OSPEEDR7) | (0x2UL << GPIO_OSPEEDR_OSPEEDR7_Pos);
    GPIOB->PUPDR &= ~GPIO_PUPDR_PUPDR7;
    GPIOB->AFR[0] = (GPIOB->AFR[0] & ~GPIO_AFRL_AFRL7) | (0x7UL << GPIO_AFRL_AFRL7_Pos);
}

static void ConfigureClocks(void) {
    RCC->AHB1ENR |= RCC_AHB1ENR_DMA2EN;
    RCC->APB2ENR |= RCC_APB2ENR_USART1EN;
    (void)RCC->AHB1ENR;
    (void)RCC->APB2ENR;
}

static void ConfigureRxDma(void) {
    DMA2_Stream5->CR &= ~DMA_SxCR_EN;
    WaitForDmaStreamDisabled(DMA2_Stream5);
    DMA2->HIFCR = kDmaRxClearFlags;

    DMA2_Stream5->PAR = (uint32_t)&USART1->RDR;
    DMA2_Stream5->M0AR = (uint32_t)g_rxDmaBuffer;
    DMA2_Stream5->NDTR = kRxDmaBufferSize;
    DMA2_Stream5->FCR = 0U;
    DMA2_Stream5->CR = DMA_SxCR_MINC | DMA_SxCR_CIRC | DMA_SxCR_PL_1 | DMA_SxCR_HTIE | DMA_SxCR_TCIE |
                       DMA_SxCR_TEIE | (4UL << DMA_SxCR_CHSEL_Pos);
    InvalidateDCacheByAddr(g_rxDmaBuffer, sizeof(g_rxDmaBuffer));
    DMA2_Stream5->CR |= DMA_SxCR_EN;
}

static void ConfigureTxDma(void) {
    DMA2_Stream7->CR &= ~DMA_SxCR_EN;
    WaitForDmaStreamDisabled(DMA2_Stream7);
    DMA2->HIFCR = kDmaTxClearFlags;

    DMA2_Stream7->PAR = (uint32_t)&USART1->TDR;
    DMA2_Stream7->M0AR = 0U;
    DMA2_Stream7->NDTR = 0U;
    DMA2_Stream7->FCR = 0U;
    DMA2_Stream7->CR = DMA_SxCR_MINC | DMA_SxCR_DIR_0 | DMA_SxCR_TCIE | DMA_SxCR_TEIE |
                       (4UL << DMA_SxCR_CHSEL_Pos);
}

static void ConfigureUsart(void) {
    USART1->CR1 &= ~USART_CR1_UE;
    USART1->CR1 = 0U;
    USART1->CR2 = 0U;
    USART1->CR3 = 0U;
    USART1->ICR = USART_ICR_IDLECF | USART_ICR_ORECF | USART_ICR_NCF | USART_ICR_FECF | USART_ICR_PECF;
    USART1->BRR = (GetPclk2Frequency() + (kUsartBaudRate / 2U)) / kUsartBaudRate;
    USART1->CR3 = USART_CR3_DMAR | USART_CR3_DMAT;
    USART1->CR1 = USART_CR1_IDLEIE | USART_CR1_RE | USART_CR1_TE | USART_CR1_UE;
}

static size_t GetTxUsedUnsafe(void) {
    if (g_txHeadIndex >= g_txTailIndex) {
        return g_txHeadIndex - g_txTailIndex;
    }
    return kTxRingBufferSize - (g_txTailIndex - g_txHeadIndex);
}

static size_t GetTxFreeUnsafe(void) {
    return (kTxRingBufferSize - 1U) - GetTxUsedUnsafe();
}

static void StartTxDmaUnsafe(void) {
    if (g_txDmaActive || (g_txHeadIndex == g_txTailIndex)) {
        return;
    }

    const size_t chunkLength = (g_txHeadIndex > g_txTailIndex)
                                   ? (g_txHeadIndex - g_txTailIndex)
                                   : (kTxRingBufferSize - g_txTailIndex);
    if (chunkLength == 0U) {
        return;
    }

    CleanDCacheByAddr(&g_txRingBuffer[g_txTailIndex], chunkLength);
    DMA2_Stream7->CR &= ~DMA_SxCR_EN;
    WaitForDmaStreamDisabled(DMA2_Stream7);
    DMA2->HIFCR = kDmaTxClearFlags;
    DMA2_Stream7->M0AR = (uint32_t)&g_txRingBuffer[g_txTailIndex];
    DMA2_Stream7->NDTR = (uint32_t)chunkLength;
    g_txDmaLength = chunkLength;
    g_txDmaActive = true;
    DMA2_Stream7->CR |= DMA_SxCR_EN;
}

static size_t GetRxWriteIndex(void) {
    return (kRxDmaBufferSize - (size_t)DMA2_Stream5->NDTR) % kRxDmaBufferSize;
}

static size_t GetRxContiguousReadable(const uint8_t **data) {
    InvalidateDCacheByAddr(g_rxDmaBuffer, sizeof(g_rxDmaBuffer));
    const size_t writeIndex = GetRxWriteIndex();
    if (writeIndex == g_rxReadIndex) {
        *data = NULL;
        return 0U;
    }
    *data = &g_rxDmaBuffer[g_rxReadIndex];
    if (writeIndex > g_rxReadIndex) {
        return writeIndex - g_rxReadIndex;
    }
    return kRxDmaBufferSize - g_rxReadIndex;
}

static void AdvanceRxRead(size_t count) {
    g_rxReadIndex = (g_rxReadIndex + count) % kRxDmaBufferSize;
}

void UartDmaStdio_Init(void) {
    g_rxReadIndex = 0U;
    g_txHeadIndex = 0U;
    g_txTailIndex = 0U;
    g_txDmaLength = 0U;
    g_txDmaActive = false;

    g_rxSem = xSemaphoreCreateBinaryStatic(&g_rxSemBuffer);
    g_txSem = xSemaphoreCreateBinaryStatic(&g_txSemBuffer);

    ConfigureClocks();
    ConfigureGpio();
    ConfigureRxDma();
    ConfigureTxDma();
    ConfigureUsart();

    NVIC_SetPriority(DMA2_Stream5_IRQn, configLIBRARY_MAX_SYSCALL_INTERRUPT_PRIORITY);
    NVIC_EnableIRQ(DMA2_Stream5_IRQn);
    NVIC_SetPriority(DMA2_Stream7_IRQn, configLIBRARY_MAX_SYSCALL_INTERRUPT_PRIORITY);
    NVIC_EnableIRQ(DMA2_Stream7_IRQn);
    NVIC_SetPriority(USART1_IRQn, configLIBRARY_MAX_SYSCALL_INTERRUPT_PRIORITY);
    NVIC_EnableIRQ(USART1_IRQn);
}

int UartDmaStdio_Write(const char *ptr, int len) {
    if ((ptr == NULL) || (len <= 0)) {
        return 0;
    }

    int written = 0;
    while (written < len) {
        bool shouldWait = false;
        {
            const uint32_t primask = IrqLock();
            const size_t freeSpace = GetTxFreeUnsafe();
            if (freeSpace == 0U) {
                StartTxDmaUnsafe();
                shouldWait = true;
            } else {
                const size_t remaining = (size_t)(len - written);
                const size_t chunk = (freeSpace < remaining) ? freeSpace : remaining;
                const size_t tailRoom = kTxRingBufferSize - g_txHeadIndex;
                const size_t firstPart = (chunk < tailRoom) ? chunk : tailRoom;
                const size_t secondPart = chunk - firstPart;
                memcpy(&g_txRingBuffer[g_txHeadIndex], ptr + written, firstPart);
                if (secondPart != 0U) {
                    memcpy(g_txRingBuffer, ptr + written + firstPart, secondPart);
                }
                g_txHeadIndex = (g_txHeadIndex + chunk) % kTxRingBufferSize;
                written += (int)chunk;
                StartTxDmaUnsafe();
            }
            IrqUnlock(primask);
        }
        if (shouldWait) {
            WaitForEvent(g_txSem, kTxWaitTimeoutTicks);
        }
    }
    return written;
}

int UartDmaStdio_Read(char *ptr, int len) {
    if ((ptr == NULL) || (len <= 0)) {
        return 0;
    }

    int received = 0;
    while (received < len) {
        const uint8_t *chunkData = NULL;
        size_t chunkLength = 0U;
        {
            const uint32_t primask = IrqLock();
            chunkLength = GetRxContiguousReadable(&chunkData);
            IrqUnlock(primask);
        }
        if (chunkLength == 0U) {
            WaitForEvent(g_rxSem, portMAX_DELAY);
            continue;
        }
        const size_t remaining = (size_t)(len - received);
        const size_t toCopy = (chunkLength < remaining) ? chunkLength : remaining;
        memcpy(ptr + received, chunkData, toCopy);
        received += (int)toCopy;
        {
            const uint32_t primask = IrqLock();
            AdvanceRxRead(toCopy);
            IrqUnlock(primask);
        }
        break;
    }
    return received > 0 ? received : -1;
}

int UartDmaStdio_TryRead(char *ptr, int len) {
    if ((ptr == NULL) || (len <= 0)) {
        return 0;
    }
    const uint8_t *chunkData = NULL;
    size_t chunkLength = 0U;
    const uint32_t primask = IrqLock();
    chunkLength = GetRxContiguousReadable(&chunkData);
    if (chunkLength == 0U) {
        IrqUnlock(primask);
        return 0;
    }
    const size_t toCopy = (chunkLength < (size_t)len) ? chunkLength : (size_t)len;
    memcpy(ptr, chunkData, toCopy);
    AdvanceRxRead(toCopy);
    IrqUnlock(primask);
    return (int)toCopy;
}

int UartDmaStdio_WaitRead(char *ptr, int len, uint32_t timeoutMs) {
    const int received = UartDmaStdio_TryRead(ptr, len);
    if (received > 0) {
        return received;
    }
    WaitForEvent(g_rxSem, pdMS_TO_TICKS(timeoutMs));
    return UartDmaStdio_TryRead(ptr, len);
}

static void HandleUsartIrq(void) {
    const uint32_t isr = USART1->ISR;
    if ((isr & USART_ISR_IDLE) != 0U) {
        USART1->ICR = USART_ICR_IDLECF;
        SignalFromIsr(g_rxSem);
    }
    if ((isr & (USART_ISR_ORE | USART_ISR_NE | USART_ISR_FE | USART_ISR_PE)) != 0U) {
        USART1->ICR = USART_ICR_ORECF | USART_ICR_NCF | USART_ICR_FECF | USART_ICR_PECF;
        SignalFromIsr(g_rxSem);
    }
}

static void HandleRxDmaIrq(void) {
    const uint32_t hisr = DMA2->HISR;
    DMA2->HIFCR = kDmaRxClearFlags;
    if ((hisr & DMA_HISR_TEIF5) != 0U) {
        FailFast();
    }
    if ((hisr & (DMA_HISR_HTIF5 | DMA_HISR_TCIF5)) != 0U) {
        SignalFromIsr(g_rxSem);
    }
}

static void HandleTxDmaIrq(void) {
    const uint32_t hisr = DMA2->HISR;
    DMA2->HIFCR = kDmaTxClearFlags;
    if ((hisr & DMA_HISR_TEIF7) != 0U) {
        FailFast();
    }
    if ((hisr & DMA_HISR_TCIF7) == 0U) {
        return;
    }
    DMA2_Stream7->CR &= ~DMA_SxCR_EN;
    WaitForDmaStreamDisabled(DMA2_Stream7);
    g_txTailIndex = (g_txTailIndex + g_txDmaLength) % kTxRingBufferSize;
    g_txDmaLength = 0U;
    g_txDmaActive = false;
    StartTxDmaUnsafe();
    SignalFromIsr(g_txSem);
}

void USART1_IRQHandler(void) { HandleUsartIrq(); }
void DMA2_Stream5_IRQHandler(void) { HandleRxDmaIrq(); }
void DMA2_Stream7_IRQHandler(void) { HandleTxDmaIrq(); }

bool UartDmaStdio_TryGetChar(char *out) {
    if (out == NULL) {
        return false;
    }
    char ch = 0;
    if (UartDmaStdio_TryRead(&ch, 1) == 1) {
        *out = ch;
        return true;
    }
    return false;
}

bool UartDmaStdio_WaitChar(char *out, uint32_t timeoutMs) {
    if (out == NULL) {
        return false;
    }
    return UartDmaStdio_WaitRead(out, 1, timeoutMs) == 1;
}
