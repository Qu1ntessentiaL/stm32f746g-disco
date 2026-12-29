#include "fatfs_mount.h"

#include "ff_gen_drv.h"
#include "sd_diskio_dma.h"
#include "stm32746g_discovery_sd.h"

#define SHELL_LOG_TAG "fatfs"
#include "shell_log.h"

static FATFS s_fs __attribute__((aligned(32)));
static FRESULT s_lastError = FR_OK;
static bool s_mounted;
static bool s_driverLinked;
static char s_path[4];
static uint8_t s_work[_MAX_SS] __attribute__((aligned(32)));

static void SetDrivePath(void) {
    s_path[0] = '0';
    s_path[1] = ':';
    s_path[2] = '/';
    s_path[3] = '\0';
}

const char *FatFs_ResultString(FRESULT result) {
    static const char *const names[] = {
        "FR_OK", "FR_DISK_ERR", "FR_INT_ERR", "FR_NOT_READY", "FR_NO_FILE",
        "FR_NO_PATH", "FR_INVALID_NAME", "FR_DENIED", "FR_EXIST", "FR_INVALID_OBJECT",
        "FR_WRITE_PROTECTED", "FR_INVALID_DRIVE", "FR_NOT_ENABLED", "FR_NO_FILESYSTEM",
        "FR_MKFS_ABORTED", "FR_TIMEOUT", "FR_LOCKED", "FR_NOT_ENOUGH_CORE",
        "FR_TOO_MANY_OPEN_FILES", "FR_INVALID_PARAMETER"};
    if ((unsigned)result >= (sizeof(names) / sizeof(names[0]))) {
        return "FR_UNKNOWN";
    }
    return names[result];
}

FRESULT FatFs_LastError(void) { return s_lastError; }
bool FatFs_IsMounted(void) { return s_mounted; }

FRESULT FatFs_Init(void) {
    SetDrivePath();
    if (BSP_SD_Init() != MSD_OK) {
        s_lastError = FR_NOT_READY;
        SHELL_LOG_ERROR("SD card init failed\r\n");
        return s_lastError;
    }

    if (FATFS_LinkDriver(&SD_Driver, s_path) != 0) {
        s_lastError = FR_INVALID_DRIVE;
        return s_lastError;
    }
    s_driverLinked = true;

    s_lastError = f_mount(&s_fs, s_path, 1);
    if (s_lastError == FR_OK) {
        s_mounted = true;
        SHELL_LOG_INFO("Filesystem mounted on 0:\r\n");
        return FR_OK;
    }

    if (s_lastError != FR_NO_FILESYSTEM) {
        SHELL_LOG_ERROR("Mount failed: %s\r\n", FatFs_ResultString(s_lastError));
        return s_lastError;
    }

    SHELL_LOG_INFO("No filesystem, creating FAT32\r\n");
    s_lastError = f_mkfs(s_path, FM_FAT32, 0, s_work, sizeof(s_work));
    if (s_lastError != FR_OK) {
        return s_lastError;
    }
    s_lastError = f_mount(&s_fs, s_path, 1);
    s_mounted = (s_lastError == FR_OK);
    return s_lastError;
}
