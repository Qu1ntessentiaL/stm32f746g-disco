#include <ctype.h>
#include <stdlib.h>

#include "gpio.h"
#include "shell_cmd.h"

static GPIO_TypeDef *PortByName(char name) {
    switch (toupper((unsigned char)name)) {
        case 'A': return GPIOA;
        case 'B': return GPIOB;
        case 'C': return GPIOC;
        case 'D': return GPIOD;
        case 'E': return GPIOE;
        case 'F': return GPIOF;
        case 'G': return GPIOG;
        case 'H': return GPIOH;
        case 'I': return GPIOI;
#ifdef GPIOJ
        case 'J': return GPIOJ;
#endif
#ifdef GPIOK
        case 'K': return GPIOK;
#endif
        default: return NULL;
    }
}

static bool ParsePin(const char *text, GPIO_TypeDef **port, uint8_t *pin) {
    if (!text || toupper((unsigned char)text[0]) != 'P') {
        return false;
    }
    *port = PortByName(text[1]);
    if (!*port) {
        return false;
    }
    char *end = NULL;
    const unsigned long value = strtoul(text + 2, &end, 10);
    if (end == text + 2 || *end != '\0' || value > 15UL) {
        return false;
    }
    *pin = (uint8_t)value;
    return true;
}

static WSH_SHELL_RET_STATE_t GpioRead(const ShellArg_t *pcArg) {
    GPIO_TypeDef *port = NULL;
    uint8_t pin = 0;
    if (!ParsePin(pcArg->Text, &port, &pin)) {
        WSH_SHELL_PRINT_ERR("Use pin name like PI1\r\n");
        return WSH_SHELL_RET_STATE_ERR_PARAM;
    }
    WSH_SHELL_PRINT_INFO("%s = %u\r\n", pcArg->Text, GpioReg_Read(port, pin) ? 1U : 0U);
    return WSH_SHELL_RET_STATE_SUCCESS;
}

static WSH_SHELL_RET_STATE_t GpioSet(const ShellArg_t *pcArg) {
    GPIO_TypeDef *port = NULL;
    uint8_t pin = 0;
    if (!ParsePin(pcArg->Text, &port, &pin)) {
        return WSH_SHELL_RET_STATE_ERR_PARAM;
    }
    GpioReg_Init(port, pin, GPIO_REG_MODE_OUTPUT, GPIO_REG_OUT_PUSHPULL, GPIO_REG_PULL_NONE, GPIO_REG_SPEED_LOW);
    GpioReg_Set(port, pin);
    WSH_SHELL_PRINT_INFO("%s set\r\n", pcArg->Text);
    return WSH_SHELL_RET_STATE_SUCCESS;
}

static WSH_SHELL_RET_STATE_t GpioReset(const ShellArg_t *pcArg) {
    GPIO_TypeDef *port = NULL;
    uint8_t pin = 0;
    if (!ParsePin(pcArg->Text, &port, &pin)) {
        return WSH_SHELL_RET_STATE_ERR_PARAM;
    }
    GpioReg_Init(port, pin, GPIO_REG_MODE_OUTPUT, GPIO_REG_OUT_PUSHPULL, GPIO_REG_PULL_NONE, GPIO_REG_SPEED_LOW);
    GpioReg_Reset(port, pin);
    WSH_SHELL_PRINT_INFO("%s reset\r\n", pcArg->Text);
    return WSH_SHELL_RET_STATE_SUCCESS;
}

#define CMD_GPIO_OPTS(X) \
    X(WSH_SHELL_OPT_STR(WSH_SHELL_OPT_ACCESS_READ, "-r", "--read", "Read pin, e.g. PI1"), GpioRead) \
    X(WSH_SHELL_OPT_STR(WSH_SHELL_OPT_ACCESS_WRITE, "-s", "--set", "Drive pin high"), GpioSet) \
    X(WSH_SHELL_OPT_STR(WSH_SHELL_OPT_ACCESS_WRITE, "-c", "--clear", "Drive pin low"), GpioReset)
SHELL_COMMAND(gpio, WSH_SHELL_CMD_GROUP_HARDWARE, "Read or drive a GPIO pin", CMD_GPIO_OPTS);
