/**
 * @file FatFsWrapper.h
 * @brief Обертка для работы с файловой системой FatFS
 */

#ifndef FATFS_WRAPPER_H
#define FATFS_WRAPPER_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "stm32f7xx.h"

#include "ff.h"
#include "ff_gen_drv.h"
#include "sd_diskio_dma.h"
#include "stm32746g_discovery_sd.h"
#include "uart_log.h"

/// Макрос, устанавливающий режим полной очистки в функции DeInit()
#define FATFS_FULL_CLEANUP 0

/**
 * @brief Возможные результаты операций (соответствует кодам FatFs FRESULT)
 */
typedef enum {
    FATFS_OK = FR_OK,
    FATFS_DISK_ERR = FR_DISK_ERR,
    FATFS_INT_ERR = FR_INT_ERR,
    FATFS_NOT_READY = FR_NOT_READY,
    FATFS_NO_FILE = FR_NO_FILE,
    FATFS_NO_PATH = FR_NO_PATH,
    FATFS_INVALID_NAME = FR_INVALID_NAME,
    FATFS_DENIED = FR_DENIED,
    FATFS_EXIST = FR_EXIST,
    FATFS_INVALID_OBJECT = FR_INVALID_OBJECT,
    FATFS_WRITE_PROTECTED = FR_WRITE_PROTECTED,
    FATFS_INVALID_DRIVE = FR_INVALID_DRIVE,
    FATFS_NOT_ENABLED = FR_NOT_ENABLED,
    FATFS_NO_FILESYSTEM = FR_NO_FILESYSTEM,
    FATFS_MKFS_ABORTED = FR_MKFS_ABORTED,
    FATFS_TIMEOUT = FR_TIMEOUT,
    FATFS_LOCKED = FR_LOCKED,
    FATFS_NOT_ENOUGH_CORE = FR_NOT_ENOUGH_CORE,
    FATFS_TOO_MANY_OPEN_FILES = FR_TOO_MANY_OPEN_FILES,
    FATFS_INVALID_PARAMETER = FR_INVALID_PARAMETER
} FatFsResult;

typedef struct {
    FATFS fs;                             ///< Объект файловой системы FatFs
    FIL file;                             ///< Объект файла
    DIR dir;                              ///< Объект директории
    FatFsResult lastError;                ///< Последняя ошибка
    bool mounted;                         ///< Флаг монтирования ФС
    bool fileOpen;                        ///< Флаг открытого файла
    bool dirOpen;                         ///< Флаг открытой директории
    char path[8];                         ///< Текущий путь
    uint8_t currentDrive;                 ///< Текущий активный диск
    const Diskio_drvTypeDef *sdDriver;    ///< Указатель на структуру низкоуровневого драйвера диска
    uint8_t workBuffer[_MAX_SS];          ///< Рабочий буфер для операций ФС
    BSP_SD_CardInfo cardInfo;             ///< Информация о SD-карте
} FatFsWrapper;

typedef void (*FatFsLsCallback)(const char *name, void *ctx);

void FatFsWrapper_Construct(FatFsWrapper *self, const Diskio_drvTypeDef *sdDriver);
void FatFsWrapper_Destroy(FatFsWrapper *self);

const FATFS *FatFsWrapper_GetFsObj(const FatFsWrapper *self);
const FIL *FatFsWrapper_GetFileObj(const FatFsWrapper *self);

FatFsResult FatFsWrapper_Init(FatFsWrapper *self);
FatFsResult FatFsWrapper_DeInit(FatFsWrapper *self);

FatFsResult FatFsWrapper_Mount(FatFsWrapper *self, uint8_t drive);
FatFsResult FatFsWrapper_Remount(FatFsWrapper *self, uint8_t newDrive);
FatFsResult FatFsWrapper_Unmount(FatFsWrapper *self);

FatFsResult FatFsWrapper_Open(FatFsWrapper *self, const char *path, uint8_t mode);
FatFsResult FatFsWrapper_Close(FatFsWrapper *self);
FatFsResult FatFsWrapper_Read(FatFsWrapper *self, uint8_t *buffer, uint32_t size, uint32_t *bytesRead);
FatFsResult FatFsWrapper_Write(FatFsWrapper *self, const uint8_t *data, uint32_t size, uint32_t *bytesWritten);
FatFsResult FatFsWrapper_Seek(FatFsWrapper *self, uint32_t offset);
FatFsResult FatFsWrapper_Truncate(FatFsWrapper *self);
FatFsResult FatFsWrapper_Sync(FatFsWrapper *self);

FatFsResult FatFsWrapper_Mkdir(FatFsWrapper *self, const char *path);
FatFsResult FatFsWrapper_Rmdir(FatFsWrapper *self, const char *path);
FatFsResult FatFsWrapper_Ls(FatFsWrapper *self, const char *path, FatFsLsCallback callback, void *ctx);

FatFsResult FatFsWrapper_Exists(FatFsWrapper *self, const char *path);
FatFsResult FatFsWrapper_Size(FatFsWrapper *self, const char *path, uint32_t *fileSize);
FatFsResult FatFsWrapper_Remove(FatFsWrapper *self, const char *path);
FatFsResult FatFsWrapper_Rename(FatFsWrapper *self, const char *oldPath, const char *newPath);

const char *FatFsWrapper_ResultToString(FatFsResult res);
FatFsResult FatFsWrapper_GetLastError(const FatFsWrapper *self);
void FatFsWrapper_GetFileExtension(const char *path, char *out, size_t outLen);
void FatFsWrapper_GetFileName(const char *path, char *out, size_t outLen);

#endif /* FATFS_WRAPPER_H */
