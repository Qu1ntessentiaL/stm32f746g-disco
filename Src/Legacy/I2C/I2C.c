#include "I2C.h"

#include <string.h>

extern SemaphoreHandle_t twiSemaphore;

static I2C_Driver *s_i2cInstance = NULL;

static uint8_t I2C_Crc8(uint8_t *buffer, uint8_t length) {
    uint8_t crc = 0x82;

    while (length--) {
        crc ^= *buffer++;

        for (uint8_t i = 0; i < 8; i++) {
            crc = (crc & 1) ? (crc >> 1) ^ 0x8C : crc >> 1;
        }
    }
    return crc;
}

static void I2C_MasterTxCpltCallback(void) {
    BaseType_t xHigherPriorityTaskWoken = pdFALSE;
    xSemaphoreGiveFromISR(twiSemaphore, &xHigherPriorityTaskWoken);
    portYIELD_FROM_ISR(xHigherPriorityTaskWoken);
}

static void I2C_MasterRxCpltCallback(void) {
    BaseType_t xHigherPriorityTaskWoken = pdFALSE;
    xSemaphoreGiveFromISR(twiSemaphore, &xHigherPriorityTaskWoken);
    portYIELD_FROM_ISR(xHigherPriorityTaskWoken);
}

static void I2C_ErrorCallback(void) {
}

static void I2C_MasterTxCpltCallbackWrapper(I2C_HandleTypeDef *hi2c) {
    (void) hi2c;
    if (s_i2cInstance != NULL) {
        I2C_MasterTxCpltCallback();
    }
}

static void I2C_MasterRxCpltCallbackWrapper(I2C_HandleTypeDef *hi2c) {
    (void) hi2c;
    if (s_i2cInstance != NULL) {
        I2C_MasterRxCpltCallback();
    }
}

static void I2C_ErrorCallbackWrapper(I2C_HandleTypeDef *hi2c) {
    (void) hi2c;
    if (s_i2cInstance != NULL) {
        I2C_ErrorCallback();
    }
}

void I2C_Construct(I2C_Driver *self, I2C_HandleTypeDef *hi2c) {
    self->hi2c = hi2c;
    if (self->hi2c == NULL) {
        print_log(ERROR_LOG, "Received NULL!\r\n");
    }
}

void I2C_Init(I2C_Driver *self) {
    s_i2cInstance = self;

    HAL_I2C_RegisterCallback(self->hi2c,
                             HAL_I2C_MASTER_TX_COMPLETE_CB_ID,
                             I2C_MasterTxCpltCallbackWrapper);
    HAL_I2C_RegisterCallback(self->hi2c,
                             HAL_I2C_MASTER_RX_COMPLETE_CB_ID,
                             I2C_MasterRxCpltCallbackWrapper);
    HAL_I2C_RegisterCallback(self->hi2c,
                             HAL_I2C_ERROR_CB_ID,
                             I2C_ErrorCallbackWrapper);
}

uint8_t I2C_BusScan(I2C_Driver *self, uint8_t *addr_array_ptr) {
    print_log(DEBUG_LOG, "Scanning I2C bus (finding device's 7-bit address)...\r\n");
    uint8_t cnt = 0;
    for (uint8_t address = 0x03; address <= 0x7F; address++) {
        uint8_t i2cAddress = address << 1;
        if (HAL_I2C_IsDeviceReady(self->hi2c, i2cAddress, 5, 100) == HAL_OK) {
            addr_array_ptr[cnt] = address;
            print_log(DEBUG_LOG, "Device found at address: 0x%02X\r\n", address);
            cnt++;
        }
    }
    print_log(DEBUG_LOG, "Scan complete. %d devices found.\r\n", cnt);
    return cnt;
}

bool I2C_PutData(I2C_Driver *self, I2C_Orders order, uint16_t value, uint8_t addr) {
    if (order < 2 || order > 8) {
#if (LL_COM_LOG == 1)
        print_log(ERROR_LOG, "Incorrect input order\r\n");
#endif
        return false;
    }

    static uint8_t data_tx[4];

    data_tx[0] = addr;
    data_tx[1] = (uint8_t) order;
    data_tx[2] = (uint8_t) (value & 0xFF);
    data_tx[3] = (uint8_t) ((value >> 8) & 0xFF);

    uint8_t crc = I2C_Crc8(data_tx, sizeof(data_tx));

    data_tx[0] = data_tx[1];
    data_tx[1] = data_tx[2];
    data_tx[2] = data_tx[3];
    data_tx[3] = crc;

    if (HAL_I2C_Master_Seq_Transmit_IT(self->hi2c, addr, data_tx, sizeof(data_tx), I2C_FIRST_FRAME) != HAL_OK) {
#if (LL_COM_LOG == 1)
        print_log(ERROR_LOG, "MasterSeqTransmitIT error\r\n");
#endif
    }

    if (xSemaphoreTake(twiSemaphore, pdMS_TO_TICKS(50)) != pdPASS) {
#if (LL_COM_LOG == 1)
        print_log(ERROR_LOG, "I2C TX timeout\r\n");
#endif
        return false;
    }

    static uint8_t data_rx[4];

    if (HAL_I2C_Master_Seq_Receive_IT(self->hi2c, addr, data_rx, sizeof(data_rx) - 1, I2C_LAST_FRAME) != HAL_OK) {
#if (LL_COM_LOG == 1)
        print_log(ERROR_LOG, "MasterSeqReceiveIT error\r\n");
#endif
    }

    if (xSemaphoreTake(twiSemaphore, pdMS_TO_TICKS(500)) != pdTRUE) {
        print_log(ERROR_LOG, "I2C RX timeout\r\n");
        return false;
    }

    data_rx[3] = data_rx[2];
    data_rx[2] = data_rx[1];
    data_rx[1] = data_rx[0];
    data_rx[0] = addr;

    if (I2C_Crc8(data_rx, 4) != 0) {
#if (LL_COM_LOG == 1)
        print_log(ERROR_LOG, "CRC error\r\n");
#endif
        return false;
    }

    return true;
}

bool I2C_GetData(I2C_Driver *self, I2C_Orders order, uint8_t *value, uint8_t *length, uint8_t addr) {
    if (order != I2C_GET_VERSION && order != I2C_GET_STATE) {
#if (LL_COM_LOG == 1)
        print_log(ERROR_LOG, "Incorrect input order\r\n");
#endif
        return false;
    }

    static uint8_t data_tx[2];

    if (order == I2C_GET_STATE) {
        data_tx[0] = I2C_GET_STATE;
        data_tx[1] = 0xE1;
    } else {
        data_tx[0] = I2C_GET_VERSION;
        data_tx[1] = 0x23;
    }

    if (HAL_I2C_Master_Seq_Transmit_IT(self->hi2c, addr, data_tx, sizeof(data_tx), I2C_FIRST_FRAME) != HAL_OK) {
#if (LL_COM_LOG == 1)
        print_log(ERROR_LOG, "MasterSeqTransmitIT error\r\n");
#endif
    }

    if (xSemaphoreTake(twiSemaphore, pdMS_TO_TICKS(500)) != pdTRUE) {
#if (LL_COM_LOG == 1)
        print_log(ERROR_LOG, "I2C TX timeout\r\n");
#endif
        return false;
    }

    static uint8_t data_rx[5];

    if (HAL_I2C_Master_Seq_Receive_IT(self->hi2c, addr, data_rx, sizeof(data_rx) - 1, I2C_LAST_FRAME) != HAL_OK) {
#if (LL_COM_LOG == 1)
        print_log(ERROR_LOG, "MasterSeqReceiveIT error\r\n");
#endif
    }

    if (xSemaphoreTake(twiSemaphore, pdMS_TO_TICKS(500)) != pdTRUE) {
#if (LL_COM_LOG == 1)
        print_log(ERROR_LOG, "I2C RX timeout\r\n");
#endif
        return false;
    }

    data_rx[4] = data_rx[3];
    data_rx[3] = data_rx[2];
    data_rx[2] = data_rx[1];
    data_rx[1] = data_rx[0];
    data_rx[0] = addr;

    if (I2C_Crc8(data_rx, 5) != 0) {
#if (LL_COM_LOG == 1)
        print_log(ERROR_LOG, "CRC error\r\n");
#endif
        return false;
    }

    if (data_rx[1] != 3) {
#if (LL_COM_LOG == 1)
        print_log(ERROR_LOG, "Received packet's length incorrect\r\n");
#endif
        return false;
    }

    memcpy(value, &data_rx[2], *length = data_rx[1] - 1);

    return true;
}
