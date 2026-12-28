#ifndef I2C_DRIVER_H
#define I2C_DRIVER_H

#include <stdbool.h>
#include <stdint.h>

#include "stm32f7xx.h"
#include "uart_log.h"

#include "FreeRTOS.h"
#include "semphr.h"

typedef enum {
    I2C_GET_VERSION = 1,      ///< 2 bytes (version number)
    I2C_SET_MONO_CUT_PWR,     ///< 2 bytes (the Powers struct)
    I2C_SET_MONO_MIX_PWR,
    I2C_SET_MONO_COAG_PWR,
    I2C_SET_BI_CUT_PWR,
    I2C_SET_BI_MIX_PWR,
    I2C_SET_BI_COAG_PWR,
    I2C_SET_TIMEOUT,          ///< 2 bytes (in seconds)
    I2C_GET_STATE,            ///< 2 byte (States struct)
    I2C_GET_RESET_CODE,       ///< 1 byte (MCUCSR value)
    I2C_ORDER_END
} I2C_Orders;

typedef struct {
    I2C_HandleTypeDef *hi2c;
} I2C_Driver;

void I2C_Construct(I2C_Driver *self, I2C_HandleTypeDef *hi2c);
void I2C_Init(I2C_Driver *self);
uint8_t I2C_BusScan(I2C_Driver *self, uint8_t *addr_array_ptr);
bool I2C_PutData(I2C_Driver *self, I2C_Orders order, uint16_t value, uint8_t addr);
bool I2C_GetData(I2C_Driver *self, I2C_Orders order, uint8_t *value, uint8_t *length, uint8_t addr);

#endif /* I2C_DRIVER_H */
