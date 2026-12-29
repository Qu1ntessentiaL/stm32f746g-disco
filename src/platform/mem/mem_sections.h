#pragma once

#ifdef __cplusplus
extern "C" {
#endif

#define MEM_ATTR(sec, align) \
    __attribute__((section(sec), aligned(align)))

#define LCD_BUFFER     MEM_ATTR(".lvgl_buffer", 32)
#define EXTFLASH_TEXT  MEM_ATTR(".extflash_text", 4)
#define EXTFLASH_RODATA MEM_ATTR(".extflash_rodata", 4)
#define DMA_BUFFER     MEM_ATTR(".dma_buffers", 32)
#define FW_INFO        MEM_ATTR(".fw_info", 4)
#define SHELL_CMD_ENTRY MEM_ATTR(".shell_commands", 4) __attribute__((used))
#define SETTING_ENTRY  MEM_ATTR(".settings", 4) __attribute__((used))
#define SHELL_HISTORY  MEM_ATTR(".SHELL_HISTORY_DATA", 4)

#ifdef __cplusplus
}
#endif
