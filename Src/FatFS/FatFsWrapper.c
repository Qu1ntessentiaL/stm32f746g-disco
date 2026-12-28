/**
 * @file FatFsWrapper.c
 * @brief Реализация обертки для работы с файловой системой FatFS
 */

#include "FatFsWrapper.h"

#include <stdio.h>
#include <string.h>

#define FATFS_DEFAULT_DRIVE 0

static void FatFsWrapper_LogResult(const char *operation, FatFsResult res);

/**
 * @brief Инициализация объекта обертки
 * @note Инициализирует все внутренние состояния в значения по умолчанию
 */
void FatFsWrapper_Construct(FatFsWrapper *self, const Diskio_drvTypeDef *sdDriver) {
    memset(self, 0, sizeof(*self));
    self->lastError = FATFS_OK;
    self->mounted = false;
    self->fileOpen = false;
    self->dirOpen = false;
    self->currentDrive = FATFS_DEFAULT_DRIVE;
    self->sdDriver = sdDriver;
}

/**
 * @brief Освобождение ресурсов
 * @note Автоматически закрывает все открытые ресурсы (файлы, директории, размонтирует ФС)
 */
void FatFsWrapper_Destroy(FatFsWrapper *self) {
    if (self->fileOpen) {
        f_close(&self->file);
        self->fileOpen = false;
    }

    if (self->dirOpen) {
        f_closedir(&self->dir);
        self->dirOpen = false;
    }

    if (self->mounted) {
        f_mount(NULL, self->path, 0);
        self->mounted = false;
    }
}

/**
 * @brief Инициализация файловой системы и SD-карты
 * @return Результат операции (FATFS_OK при успехе)
 * @note Последовательность операций:
 * 1. Инициализация аппаратного слоя SD-карты
 * 2. Получение информации о карте
 * 3. Регистрация драйвера в FatFS
 * 4. Попытка монтирования существующей ФС
 * 5. При необходимости - создание новой ФС и повторное монтирование
 */
FatFsResult FatFsWrapper_Init(FatFsWrapper *self) {
    snprintf(self->path, sizeof(self->path), "%u:/", self->currentDrive);
    print_log(DEBUG_LOG, "m_path: %s\r\n"
                         "m_currentDrive: %u\r\n", self->path, self->currentDrive);

    /// 1. Инициализация SD/MMC карты
    if (BSP_SD_Init() != MSD_OK) {
        self->lastError = FATFS_DISK_ERR;
        print_log(ERROR_LOG, "[FatFS] SD card initialization failed (Drive: %u)\r\n", self->currentDrive);
        return self->lastError;
    }

    /// 2. Получение информации о карте
    BSP_SD_GetCardInfo(&self->cardInfo);

    /// Логирование информации о карте
    print_log(INFO_LOG,
              "[FatFS] SD Card Info (Drive: %u):\r\n"
              "  CardType: %lu\r\n"
              "  Class: %lu\r\n"
              "  RelCardAdd: %lu\r\n"
              "  LogBlockSize: %lu\r\n"
              "  LogBlockNbr: %lu bytes\r\n",
              self->currentDrive,
              self->cardInfo.CardType,
              self->cardInfo.Class,
              self->cardInfo.RelCardAdd,
              self->cardInfo.LogBlockSize,
              self->cardInfo.LogBlockNbr
    );

    /// 3. Регистрация драйвера в FatFS
    snprintf(self->path, sizeof(self->path), "%u:/", self->currentDrive);
    if (FATFS_LinkDriver(self->sdDriver, self->path) != 0) {
        self->lastError = FATFS_INVALID_DRIVE;
        print_log(ERROR_LOG, "[FatFS] Failed to link driver (Drive: %u)\r\n", self->currentDrive);
        return self->lastError;
    }

    /// 4. Попытка монтирования существующей ФС
    self->lastError = FatFsWrapper_Mount(self, self->currentDrive);
    if (self->lastError == FATFS_OK) {
        print_log(INFO_LOG, "[FatFS] Filesystem mounted successfully (Drive: %u)\r\n", self->currentDrive);
        return FATFS_OK;
    }

    /// 5. Создание новой файловой системы при необходимости
    print_log(ERROR_LOG, "[FatFS] Creating new filesystem (Drive: %u)...\r\n", self->currentDrive);

    FRESULT res;

    /// Определение версии FatFS и соответствующего вызова f_mkfs
#if FF_USE_MKFS && FF_FS_EXFAT
    /// Новая версия с поддержкой MKFS_PARM
    MKFS_PARM mkfsParams;
    mkfsParams.fmt = FM_FAT32 | FM_SFD;
    mkfsParams.n_fat = 1;
    mkfsParams.align = 0;
    mkfsParams.n_root = 512;
    mkfsParams.au_size = 0;

    res = f_mkfs(self->path, &mkfsParams, self->workBuffer, sizeof(self->workBuffer));
#else
    /// Старая версия FatFS (без MKFS_PARM)
    res = f_mkfs(self->path, FM_FAT32, 0, self->workBuffer, sizeof(self->workBuffer));
#endif

    if (res != FR_OK) {
        self->lastError = (FatFsResult) res;
        print_log(ERROR_LOG, "[FatFS] f_mkfs failed: %s (Drive: %u)\r\n",
                  FatFsWrapper_ResultToString(self->lastError), self->currentDrive);
        FATFS_UnLinkDriver(self->path);
        return self->lastError;
    }

    /// 6. Повторное монтирование после создания ФС
    self->lastError = FatFsWrapper_Mount(self, self->currentDrive);
    if (self->lastError != FATFS_OK) {
        print_log(ERROR_LOG, "[FatFS] Failed to mount after mkfs: %s (Drive: %u)\r\n",
                  FatFsWrapper_ResultToString(self->lastError), self->currentDrive);
        FATFS_UnLinkDriver(self->path);
        return self->lastError;
    }

    print_log(INFO_LOG, "[FatFS] New filesystem created and mounted (Drive: %u)\r\n", self->currentDrive);
    return FATFS_OK;
}

/**
 * @brief Деинициализация файловой системы и освобождение ресурсов
 * @return Результат операции (FATFS_OK при успехе)
 */
FatFsResult FatFsWrapper_DeInit(FatFsWrapper *self) {
    FatFsResult result = FATFS_OK;
    uint8_t current_drive = self->currentDrive;

    /// 1. Размонтирование файловой системы
    if (self->mounted) {
        result = FatFsWrapper_Unmount(self);
        if (result != FATFS_OK) {
            print_log(ERROR_LOG, "[FatFS] Unmount failed: %s (Drive: %u)\r\n",
                      FatFsWrapper_ResultToString(result), current_drive);
        }
    }

    /// 2. Очистка карты (только в режиме полной очистки)
#if (FATFS_FULL_CLEANUP == 1)
    if (BSP_MMC_IsDetected(current_drive)) {
        uint32_t erase_result = BSP_MMC_Erase(current_drive, 0, self->cardInfo.LogBlockNbr - 1);
        if (erase_result != BSP_ERROR_NONE) {
            print_log(WARN_LOG, "[FatFS] Partial erase failed: %lu (Drive: %u)\r\n",
                      erase_result, current_drive);
            if (result == FATFS_OK) {
                result = FATFS_DISK_ERR;
            }
        }
    }
#endif

    /// 3. Отключение драйвера FatFS
    if (FATFS_UnLinkDriver(self->path) != 0) {
        print_log(ERROR_LOG, "[FatFS] Failed to unlink driver (Drive: %u)\r\n", current_drive);
        if (result == FATFS_OK) {
            result = FATFS_INT_ERR;
        }
    }

    /// 4. Деинициализация SD-карты
    if (BSP_SD_DeInit() != MSD_OK) {
        print_log(ERROR_LOG, "[FatFS] SD card deinit failed (Drive: %u)\r\n", current_drive);
        if (result == FATFS_OK) {
            result = FATFS_DISK_ERR;
        }
    }

    /// 5. Сброс всех состояний
    self->mounted = false;
    self->fileOpen = false;
    self->dirOpen = false;
    self->lastError = FATFS_OK;

    print_log(INFO_LOG, "[FatFS] Deinitialized successfully (Drive: %u)\r\n", current_drive);
    return result;
}

/**
 * @brief Монтирование файловой системы
 * @param drive Номер диска
 * @return Результат операции
 */
FatFsResult FatFsWrapper_Mount(FatFsWrapper *self, uint8_t drive) {
    if (self->mounted) {
        if (drive == self->currentDrive) {
            return FATFS_OK;
        }
        FatFsResult res = FatFsWrapper_Unmount(self);
        if (res != FATFS_OK) {
            return res;
        }
    }

    self->currentDrive = drive;
    snprintf(self->path, sizeof(self->path), "%u:/", self->currentDrive);

    FRESULT res = f_mount(&self->fs, self->path, 1);
    self->lastError = (FatFsResult) res;

    if (res == FR_OK) {
        self->mounted = true;
        print_log(INFO_LOG, "Mounted drive %u\r\n", self->currentDrive);
    }

    return self->lastError;
}

FatFsResult FatFsWrapper_Remount(FatFsWrapper *self, uint8_t newDrive) {
    FatFsResult res = FatFsWrapper_Unmount(self);
    if (res != FATFS_OK) {
        return res;
    }
    return FatFsWrapper_Mount(self, newDrive);
}

/**
 * @brief Размонтирование файловой системы
 * @return Результат операции
 */
FatFsResult FatFsWrapper_Unmount(FatFsWrapper *self) {
    if (!self->mounted) {
        return FATFS_OK;
    }

    FRESULT res = f_mount(NULL, "", 0);
    self->lastError = (FatFsResult) res;

    if (res == FR_OK) {
        self->mounted = false;
    }

    return self->lastError;
}

/**
 * @brief Открытие файла
 * @param path Путь к файлу
 * @param mode Режим открытия
 * @return Результат операции
 */
FatFsResult FatFsWrapper_Open(FatFsWrapper *self, const char *path, uint8_t mode) {
    (void) mode;

    if (self->fileOpen) {
        FatFsWrapper_Close(self);
    }

    FRESULT res = f_open(&self->file, path, FA_READ | FA_WRITE | FA_OPEN_ALWAYS);
    self->lastError = (FatFsResult) res;

    if (res == FR_OK) {
        self->fileOpen = true;
    }

    return self->lastError;
}

/**
 * @brief Закрытие файла
 * @return Результат операции
 */
FatFsResult FatFsWrapper_Close(FatFsWrapper *self) {
    if (!self->fileOpen) {
        return FATFS_OK;
    }

    FRESULT res = f_close(&self->file);
    self->lastError = (FatFsResult) res;

    if (res == FR_OK) {
        self->fileOpen = false;
    }

    return self->lastError;
}

/**
 * @brief Чтение из файла
 * @param[out] buffer Буфер для данных
 * @param size Количество байт для чтения
 * @param[out] bytesRead Количество фактически прочитанных байт
 * @return Результат операции
 */
FatFsResult FatFsWrapper_Read(FatFsWrapper *self, uint8_t *buffer, uint32_t size, uint32_t *bytesRead) {
    if (!self->fileOpen) {
        return FATFS_NOT_READY;
    }

    UINT readCount = 0;
    FRESULT res = f_read(&self->file, buffer, size, &readCount);
    self->lastError = (FatFsResult) res;

    if (bytesRead != NULL) {
        *bytesRead = (res == FR_OK) ? readCount : 0;
    }

    return self->lastError;
}

/**
 * @brief Запись в файл
 * @param data Данные для записи
 * @param size Количество байт для записи
 * @param[out] bytesWritten Количество фактически записанных байт
 * @return Результат операции
 */
FatFsResult FatFsWrapper_Write(FatFsWrapper *self, const uint8_t *data, uint32_t size, uint32_t *bytesWritten) {
    if (!self->fileOpen) {
        return FATFS_NOT_READY;
    }

    UINT writtenCount = 0;
    FRESULT res = f_write(&self->file, data, size, &writtenCount);
    self->lastError = (FatFsResult) res;

    if (bytesWritten != NULL) {
        *bytesWritten = writtenCount;
    }

    return self->lastError;
}

/**
 * @brief Получение строкового представления кода ошибки
 * @param res Код ошибки
 * @return Строковое описание ошибки
 */
const char *FatFsWrapper_ResultToString(FatFsResult res) {
    static const char *fResults[] = {
            "FR_OK",
            "FR_DISK_ERR",
            "FR_INT_ERR",
            "FR_NOT_READY",
            "FR_NO_FILE",
            "FR_NO_PATH",
            "FR_INVALID_NAME",
            "FR_DENIED",
            "FR_EXIST",
            "FR_INVALID_OBJECT",
            "FR_WRITE_PROTECTED",
            "FR_INVALID_DRIVE",
            "FR_NOT_ENABLED",
            "FR_NO_FILESYSTEM",
            "FR_MKFS_ABORTED",
            "FR_TIMEOUT",
            "FR_LOCKED",
            "FR_NOT_ENOUGH_CORE",
            "FR_TOO_MANY_OPEN_FILES",
            "FR_INVALID_PARAMETER"
    };

    if ((unsigned) res >= (sizeof(fResults) / sizeof(fResults[0]))) {
        return "FR_UNKNOWN";
    }

    return fResults[(unsigned) res];
}

FatFsResult FatFsWrapper_GetLastError(const FatFsWrapper *self) {
    return self->lastError;
}

const FATFS *FatFsWrapper_GetFsObj(const FatFsWrapper *self) {
    return &self->fs;
}

const FIL *FatFsWrapper_GetFileObj(const FatFsWrapper *self) {
    return &self->file;
}

/**
 * @brief Перемещение позиции в файле
 * @param offset Смещение в байтах
 * @return Результат операции
 */
FatFsResult FatFsWrapper_Seek(FatFsWrapper *self, uint32_t offset) {
    if (!self->fileOpen) {
        return FATFS_NOT_READY;
    }

    FRESULT res = f_lseek(&self->file, offset);
    self->lastError = (FatFsResult) res;
    FatFsWrapper_LogResult("f_lseek", self->lastError);
    return self->lastError;
}

/**
 * @brief Усечение файла до текущей позиции
 * @return Результат операции
 */
FatFsResult FatFsWrapper_Truncate(FatFsWrapper *self) {
    if (!self->fileOpen) {
        return FATFS_NOT_READY;
    }

    FRESULT res = f_truncate(&self->file);
    self->lastError = (FatFsResult) res;
    FatFsWrapper_LogResult("f_truncate", self->lastError);
    return self->lastError;
}

/**
 * @brief Синхронизация изменений файла
 * @return Результат операции
 */
FatFsResult FatFsWrapper_Sync(FatFsWrapper *self) {
    if (!self->fileOpen) {
        return FATFS_NOT_READY;
    }

    FRESULT res = f_sync(&self->file);
    self->lastError = (FatFsResult) res;
    FatFsWrapper_LogResult("f_sync", self->lastError);
    return self->lastError;
}

FatFsResult FatFsWrapper_Mkdir(FatFsWrapper *self, const char *path) {
    FRESULT res = f_mkdir(path);
    self->lastError = (FatFsResult) res;
    FatFsWrapper_LogResult("f_mkdir", self->lastError);
    return self->lastError;
}

FatFsResult FatFsWrapper_Rmdir(FatFsWrapper *self, const char *path) {
    FRESULT res = f_unlink(path);
    self->lastError = (FatFsResult) res;
    FatFsWrapper_LogResult("f_unlink (rmdir)", self->lastError);
    return self->lastError;
}

/**
 * @brief Получение списка файлов в директории
 * @param path Путь к директории
 * @param callback Функция, вызываемая для каждого найденного имени
 * @param ctx Пользовательский контекст для callback
 * @return Результат операции
 */
FatFsResult FatFsWrapper_Ls(FatFsWrapper *self, const char *path, FatFsLsCallback callback, void *ctx) {
    FILINFO fno;
    DIR dir;

    FRESULT res = f_opendir(&dir, path);
    if (res != FR_OK) {
        self->lastError = (FatFsResult) res;
        FatFsWrapper_LogResult("f_opendir", self->lastError);
        return self->lastError;
    }

    while (true) {
        res = f_readdir(&dir, &fno);
        if (res != FR_OK || fno.fname[0] == 0) {
            break;
        }

        if (!(fno.fattrib & AM_HID) && callback != NULL) {
            callback(fno.fname, ctx);
        }
    }

    f_closedir(&dir);
    self->lastError = (FatFsResult) res;
    FatFsWrapper_LogResult("f_readdir", self->lastError);
    return self->lastError;
}

FatFsResult FatFsWrapper_Exists(FatFsWrapper *self, const char *path) {
    FILINFO fno;
    FRESULT res = f_stat(path, &fno);
    self->lastError = (FatFsResult) res;
    FatFsWrapper_LogResult("f_stat (exists)", self->lastError);
    return self->lastError;
}

FatFsResult FatFsWrapper_Size(FatFsWrapper *self, const char *path, uint32_t *fileSize) {
    FILINFO fno;
    FRESULT res = f_stat(path, &fno);
    if (res == FR_OK && fileSize != NULL) {
        *fileSize = fno.fsize;
    }
    self->lastError = (FatFsResult) res;
    FatFsWrapper_LogResult("f_stat (size)", self->lastError);
    return self->lastError;
}

FatFsResult FatFsWrapper_Remove(FatFsWrapper *self, const char *path) {
    FRESULT res = f_unlink(path);
    self->lastError = (FatFsResult) res;
    FatFsWrapper_LogResult("f_unlink (remove)", self->lastError);
    return self->lastError;
}

FatFsResult FatFsWrapper_Rename(FatFsWrapper *self, const char *oldPath, const char *newPath) {
    FRESULT res = f_rename(oldPath, newPath);
    self->lastError = (FatFsResult) res;
    FatFsWrapper_LogResult("f_rename", self->lastError);
    return self->lastError;
}

void FatFsWrapper_GetFileExtension(const char *path, char *out, size_t outLen) {
    if (out == NULL || outLen == 0) {
        return;
    }

    out[0] = '\0';
    if (path == NULL) {
        return;
    }

    const char *dot = strrchr(path, '.');
    if (dot != NULL && dot[1] != '\0') {
        strncpy(out, dot + 1, outLen - 1);
        out[outLen - 1] = '\0';
    }
}

void FatFsWrapper_GetFileName(const char *path, char *out, size_t outLen) {
    if (out == NULL || outLen == 0) {
        return;
    }

    out[0] = '\0';
    if (path == NULL) {
        return;
    }

    const char *slash = strrchr(path, '/');
    const char *backslash = strrchr(path, '\\');
    const char *name = path;

    if (slash != NULL && (backslash == NULL || slash > backslash)) {
        name = slash + 1;
    } else if (backslash != NULL) {
        name = backslash + 1;
    }

    strncpy(out, name, outLen - 1);
    out[outLen - 1] = '\0';
}

static void FatFsWrapper_LogResult(const char *operation, FatFsResult res) {
    if (res != FATFS_OK) {
        print_log(ERROR_LOG, "%s failed: %s\r\n", operation, FatFsWrapper_ResultToString(res));
    } else {
        print_log(DEBUG_LOG, "%s succeeded\r\n", operation);
    }
}
