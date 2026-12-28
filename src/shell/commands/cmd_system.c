#include <inttypes.h>

#include "fw_info.h"
#include "reset_cause.h"
#include "shell.h"
#include "shell_cmd.h"
#include "shell_uptime.h"
#include "stm32f7xx_hal.h"

#define UID_BASE_ADDR 0x1FF0F420UL
#define FLASH_SIZE_ADDR 0x1FF0F442UL

static WSH_SHELL_RET_STATE_t InfoShow(const ShellArg_t *pcArg) {
    (void)pcArg;
    const uint32_t *pcUid = (const uint32_t *)UID_BASE_ADDR;
    char uptime[24] = {0};
    Shell_UptimeFormat(uptime, sizeof(uptime), false);

    if (Shell_IsMachineMode()) {
        WSH_SHELL_PRINT("firmware.tag=%s\r\n", fw_info.tag);
        WSH_SHELL_PRINT("firmware.commit=%s\r\n", fw_info.commit);
        WSH_SHELL_PRINT("device.model=STM32F746\r\n");
        WSH_SHELL_PRINT("core.clock_hz=%" PRIu32 "\r\n", SystemCoreClock);
        WSH_SHELL_PRINT("uptime_ms=%" PRIu32 "\r\n", Shell_UptimeMs());
        WSH_SHELL_PRINT("reset.cause=%s\r\n", ResetCause_Describe());
        return WSH_SHELL_RET_STATE_SUCCESS;
    }

    WSH_SHELL_PRINT_INFO("Firmware:    %s (%s)\r\n", fw_info.tag, fw_info.commit);
    WSH_SHELL_PRINT_INFO("Built:       %s %s\r\n", __DATE__, __TIME__);
    WSH_SHELL_PRINT_INFO("Device:      STM32F746, %" PRIu16 " KB flash\r\n",
                         *(const uint16_t *)FLASH_SIZE_ADDR);
    WSH_SHELL_PRINT_INFO("Unique ID:   %08" PRIX32 "%08" PRIX32 "%08" PRIX32 "\r\n",
                         pcUid[2], pcUid[1], pcUid[0]);
    WSH_SHELL_PRINT_INFO("Core clock:  %" PRIu32 " MHz\r\n", SystemCoreClock / 1000000UL);
    WSH_SHELL_PRINT_INFO("Uptime:      %s\r\n", uptime);
    WSH_SHELL_PRINT_INFO("Reset cause: %s\r\n", ResetCause_Describe());
    return WSH_SHELL_RET_STATE_SUCCESS;
}

static WSH_SHELL_RET_STATE_t ResetNow(const ShellArg_t *pcArg) {
    (void)pcArg;
    WSH_SHELL_PRINT_INFO("Resetting\r\n");
    NVIC_SystemReset();
    return WSH_SHELL_RET_STATE_SUCCESS;
}

#define CMD_INFO_OPTS(X) \
    X(WSH_SHELL_OPT_NO(WSH_SHELL_OPT_ACCESS_READ, "Firmware, board, clock, uptime and last reset"), InfoShow)
SHELL_COMMAND(info, WSH_SHELL_CMD_GROUP_USER, "Firmware, board, clock, uptime and last reset", CMD_INFO_OPTS);

#define CMD_RST_OPTS(X) \
    X(WSH_SHELL_OPT_NO(WSH_SHELL_OPT_ACCESS_EXECUTE, "Reset the MCU"), ResetNow)
SHELL_COMMAND(rst, WSH_SHELL_CMD_GROUP_USER, "Reset the MCU", CMD_RST_OPTS);
