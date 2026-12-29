#include "clock_config.h"
#include "error_handler.h"
#include "fatfs_mount.h"
#include "fault_record.h"
#include "freertos_defs.h"
#include "lvgl.h"
#include "lvgl_port_tft.h"
#include "lvgl_port_touchpad.h"
#include "mpu.h"
#include "periph_init.h"
#include "reset_cause.h"
#include "settings.h"
#include "shell.h"
#include "shell_log.h"
#include "stm32f7xx_hal.h"
#include "stm32746g_discovery.h"
#include "qspi_flash.h"
#include "tasks.h"
#include "uart_dma_stdio.h"
#include "ui.h"
#include "watchdog.h"

void ConfigureTimerForRunTimeStats(void) {
    MX_TIM2_Init();
    HAL_TIM_Base_Start(&htim2);
}

uint32_t GetRuntimeCounterValue(void) {
    return __HAL_TIM_GET_COUNTER(&htim2);
}

static void Platform_Init(void) {
    ResetCause_Latch();
    Interrupts_EnableFaultHandlers();
    MPU_Config();
    SCB_InvalidateICache();
    SCB_EnableICache();
    SCB_InvalidateDCache();
    SCB_EnableDCache();
    HAL_Init();
    SystemClock_Config();
    PeriphCommonClock_Config();
    /* lv_init() включает DMA2D_IRQn. Приоритет 0 нельзя звать FreeRTOS из ISR. */
    HAL_NVIC_SetPriority(DMA2D_IRQn, 5, 0);
    BSP_LED_Init(LED_GREEN);
}

int main(void) {
    Platform_Init();

    FreeRTOS_Shell_InitComponents(true, false);
    UartDmaStdio_Init();

    const SettingsStatus_t settingsStatus = Settings_Init();
    if (settingsStatus != SETTINGS_OK && settingsStatus != SETTINGS_ERR_EMPTY) {
        SHELL_LOG_WARN("Settings: %s\r\n", Settings_StatusName(settingsStatus));
    }

    const QspiFlashStatus_t qspiStatus = QspiFlash_Init();
    if (qspiStatus != QSPI_FLASH_OK) {
        SHELL_LOG_ERROR("QSPI flash: %s at %s, hal=%lu\r\n",
                        QspiFlash_StatusName(qspiStatus), QspiFlash_LastStepName(),
                        (unsigned long)QspiFlash_LastHalError());
    }

    lv_init();
    tft_init();
    touchpad_init();
    ui_init();

    if (FatFs_Init() != FR_OK) {
        SHELL_LOG_ERROR("FatFS init failed: %s\r\n", FatFs_ResultString(FatFs_LastError()));
    }

    Tasks_Create();
    FreeRTOS_Shell_InitComponents(false, true);
    Watchdog_Start();
    vTaskStartScheduler();

    Error_Handler();
}

int _read(int file, char *ptr, int len) {
    (void)file;
    return UartDmaStdio_Read(ptr, len);
}

int _write(int file, char *ptr, int len) {
    (void)file;
    return UartDmaStdio_Write(ptr, len);
}
