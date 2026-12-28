#pragma once

#include <stdbool.h>
#include <stdint.h>
#include "stm32f7xx.h"

typedef enum { GPIO_REG_MODE_INPUT = 0, GPIO_REG_MODE_OUTPUT = 1, GPIO_REG_MODE_ALTERNATE = 2, GPIO_REG_MODE_ANALOG = 3 } GpioRegMode_t;
typedef enum { GPIO_REG_OUT_PUSHPULL = 0, GPIO_REG_OUT_OPENDRAIN = 1 } GpioRegOutType_t;
typedef enum { GPIO_REG_PULL_NONE = 0, GPIO_REG_PULL_UP = 1, GPIO_REG_PULL_DOWN = 2 } GpioRegPull_t;
typedef enum { GPIO_REG_SPEED_LOW = 0, GPIO_REG_SPEED_MEDIUM = 1, GPIO_REG_SPEED_HIGH = 2, GPIO_REG_SPEED_VERYHIGH = 3 } GpioRegSpeed_t;

void GpioReg_Init(GPIO_TypeDef *port, uint8_t pin, GpioRegMode_t mode, GpioRegOutType_t type, GpioRegPull_t pull, GpioRegSpeed_t speed);
void GpioReg_Set(GPIO_TypeDef *port, uint8_t pin);
void GpioReg_Reset(GPIO_TypeDef *port, uint8_t pin);
void GpioReg_Toggle(GPIO_TypeDef *port, uint8_t pin);
bool GpioReg_Read(GPIO_TypeDef *port, uint8_t pin);
void GpioReg_Write(GPIO_TypeDef *port, uint8_t pin, bool state);
