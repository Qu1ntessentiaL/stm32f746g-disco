#include "settings.h"
#include "shell_cmd.h"

static WSH_SHELL_RET_STATE_t CfgShow(const ShellArg_t *pcArg) {
    (void)pcArg;
    for (uint32_t i = 0; i < Settings_Count(); i++) {
        const Setting_t *setting = Settings_At(i);
        char value[24] = {0};
        Settings_Format(setting, value, sizeof(value));
        WSH_SHELL_PRINT_INFO("%-22s %s\r\n", setting->Name, value);
    }
    return WSH_SHELL_RET_STATE_SUCCESS;
}

static WSH_SHELL_RET_STATE_t CfgGet(const ShellArg_t *pcArg) {
    const Setting_t *setting = Settings_Find(pcArg->Text);
    if (!setting) {
        WSH_SHELL_PRINT_ERR("Unknown setting '%s'\r\n", pcArg->Text);
        return WSH_SHELL_RET_STATE_ERR_PARAM;
    }
    char value[24] = {0};
    Settings_Format(setting, value, sizeof(value));
    WSH_SHELL_PRINT_INFO("%s=%s\r\n", setting->Name, value);
    return WSH_SHELL_RET_STATE_SUCCESS;
}

#define CMD_CFG_OPTS(X) \
    X(WSH_SHELL_OPT_NO(WSH_SHELL_OPT_ACCESS_READ, "List settings"), CfgShow) \
    X(WSH_SHELL_OPT_STR(WSH_SHELL_OPT_ACCESS_READ, "-g", "--get", "Show one setting"), CfgGet)
SHELL_COMMAND(cfg, WSH_SHELL_CMD_GROUP_USER, "Show runtime settings", CMD_CFG_OPTS);
