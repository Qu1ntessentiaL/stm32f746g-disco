#include <string.h>

#include "fatfs_mount.h"
#include "ff.h"
#include "shell_cmd.h"

static WSH_SHELL_RET_STATE_t FsList(const ShellArg_t *pcArg) {
    const char *path = (pcArg->Text[0] != '\0') ? pcArg->Text : "0:/";
    DIR dir;
    FILINFO info;
    FRESULT res = f_opendir(&dir, path);
    if (res != FR_OK) {
        WSH_SHELL_PRINT_ERR("opendir %s: %s\r\n", path, FatFs_ResultString(res));
        return WSH_SHELL_RET_STATE_ERROR;
    }
    for (;;) {
        res = f_readdir(&dir, &info);
        if (res != FR_OK || info.fname[0] == 0) {
            break;
        }
        WSH_SHELL_PRINT_INFO("%s%s\r\n", info.fname, (info.fattrib & AM_DIR) ? "/" : "");
    }
    f_closedir(&dir);
    return WSH_SHELL_RET_STATE_SUCCESS;
}

#define CMD_FS_OPTS(X) \
    X(WSH_SHELL_OPT_NO(WSH_SHELL_OPT_ACCESS_READ, "List 0:/"), FsList) \
    X(WSH_SHELL_OPT_STR(WSH_SHELL_OPT_ACCESS_READ, "-l", "--list", "List a directory"), FsList)
SHELL_COMMAND(fs, WSH_SHELL_CMD_GROUP_USER, "List files on the SD card", CMD_FS_OPTS);
