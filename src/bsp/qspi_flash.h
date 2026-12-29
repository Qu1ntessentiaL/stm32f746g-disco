#pragma once

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/** Начало memory-mapped окна QUADSPI. */
#define QSPI_FLASH_BASE 0x90000000UL

/** W25Q128JV: 16 МБ. */
#define QSPI_FLASH_SIZE 0x01000000UL

#define QSPI_FLASH_PAGE_SIZE 256U
#define QSPI_FLASH_SECTOR_SIZE 4096U
#define QSPI_FLASH_BLOCK_SIZE 65536U

typedef enum {
    QSPI_FLASH_OK = 0,
    QSPI_FLASH_ERR_HAL,
    QSPI_FLASH_ERR_ID,
    QSPI_FLASH_ERR_READY,
    QSPI_FLASH_ERR_MAP,
    QSPI_FLASH_ERR_PARAM,
    QSPI_FLASH_ERR_BUSY
} QspiFlashStatus_t;

typedef struct {
    uint8_t Manufacturer;
    uint8_t MemoryType;
    uint8_t Capacity;
} QspiFlashId_t;

/**
 * @brief Поднимает контроллер, проверяет W25Q128 и включает memory-mapped.
 *
 * Шрифты и прочие константы в окне 0x90000000 можно читать только после
 * QSPI_FLASH_OK. Повторный вызов при уже открытом окне возвращает OK.
 */
QspiFlashStatus_t QspiFlash_Init(void);

bool QspiFlash_IsMapped(void);

void QspiFlash_GetId(QspiFlashId_t* pOut);

const char* QspiFlash_LastStepName(void);

uint32_t QspiFlash_LastHalError(void);

QspiFlashStatus_t QspiFlash_Read(uint32_t addr, void* pDst, uint32_t len);

const char* QspiFlash_StatusName(QspiFlashStatus_t status);

#ifdef __cplusplus
}
#endif
