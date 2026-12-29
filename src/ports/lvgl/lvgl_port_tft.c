#include <string.h>

#include "mem_sections.h"
#include "lvgl_port_tft.h"
#include "mpu.h"

#include "FreeRTOS.h"
#include "task.h"

#include "lvgl.h"
#include "src/draw/dma2d/lv_draw_dma2d.h"

#include "stm32f7xx_hal.h"
#include "stm32746g_discovery_lcd.h"

#define LCD_SIZE (TFT_HOR_RES * TFT_VER_RES)
#define LCD_BUFFER_BYTES (LCD_SIZE * sizeof(uint16_t))

/* Отдельный индекс нотификации, чтобы не пересекаться с прикладным кодом,
 * которому доступен индекс 0. */
#define LVGL_FLUSH_NOTIFY_INDEX 1U
/* Потерянное событие reload не должно вешать UI навсегда: кадр уже отдан LTDC,
 * теряется только синхронизация с VSYNC. */
#define LVGL_FLUSH_TIMEOUT_MS 100U

extern LTDC_HandleTypeDef hLtdcHandler;

/*
 * Панель работает в режиме LV_DISPLAY_RENDER_MODE_DIRECT: LVGL рисует сразу
 * в один из двух полноэкранных буферов в SDRAM, а последний flush кадра
 * переключает на него слой LTDC по VSYNC. Кадр никогда не копируется целиком,
 * перерисовываются только изменившиеся области.
 *
 * Обслуживания D-Cache в этом пути нет намеренно. Регион SDRAM размечен как
 * write-through, поэтому к моменту переключения слоя всё нарисованное уже
 * лежит в памяти. Порт не может чистить кэш "по областям" и в принципе:
 * в двухбуферном DIRECT-режиме LVGL дополнительно переносит во второй буфер
 * области, обновлённые в предыдущем кадре, и в flush_cb они не приходят.
 */
static uint16_t fb0[LCD_SIZE] LCD_BUFFER;
static uint16_t fb1[LCD_SIZE] LCD_BUFFER;

static lv_display_t *display;

/* Взводится в flush_cb перед запросом reload и снимается в обработчике события */
static volatile bool lvgl_sync = false;
static TaskHandle_t volatile flush_waiter = NULL;

static void flush_cb(lv_display_t *disp, const lv_area_t *area, uint8_t *px_map);
static void flush_wait_cb(lv_display_t *disp);

void tft_init(void) {
    BSP_LCD_Init();
    MPU_ConfigSdram();

    /* Гасим оба буфера, чтобы LTDC не выдал на экран мусор, оставшийся
     * в SDRAM с прошлого запуска, пока не отрисован первый кадр. */
    memset(fb0, 0, sizeof(fb0));
    memset(fb1, 0, sizeof(fb1));
    __DSB();

    /* Показываем fb1, а LVGL начнёт рисовать в fb0: так ни один кадр
     * не отрисовывается в буфер, который в этот момент выводится на экран. */
    BSP_LCD_LayerRgb565Init(0, (uint32_t)fb1);
    __HAL_LTDC_RELOAD_CONFIG(&hLtdcHandler);

    HAL_NVIC_SetPriority(LTDC_IRQn, 5, 0);
    HAL_NVIC_EnableIRQ(LTDC_IRQn);
    /* DMA2D в асинхронном режиме будит задачу LVGL из ISR. */
    HAL_NVIC_SetPriority(DMA2D_IRQn, 5, 0);
    HAL_NVIC_EnableIRQ(DMA2D_IRQn);

    BSP_LCD_DisplayOn();

    lv_tick_set_cb(HAL_GetTick);

    display = lv_display_create(TFT_HOR_RES, TFT_VER_RES);
    lv_display_set_buffers(display, fb0, fb1, LCD_BUFFER_BYTES, LV_DISPLAY_RENDER_MODE_DIRECT);
    lv_display_set_flush_cb(display, flush_cb);
    lv_display_set_flush_wait_cb(display, flush_wait_cb);
}

static void flush_cb(lv_display_t *disp, const lv_area_t *area, uint8_t *px_map) {
    /* Отрисованная область здесь не нужна: в DIRECT-режиме px_map указывает на
     * начало буфера, и на экран уходит буфер целиком. */
    (void)area;

    /* Кадр отдаётся дисплею целиком, поэтому переключение буфера делает только
     * последний flush. Прочие режимы отрисовки портом не поддерживаются -
     * подтверждаем flush, чтобы LVGL не остался заблокированным. */
    if (!lv_display_flush_is_last(disp)) {
        lv_display_flush_ready(disp);
        return;
    }

    /* Взводим handshake до запроса reload: прерывание может прийти ещё
     * до выхода из этой функции, и его пробуждение нельзя потерять. */
    lvgl_sync = false;
    flush_waiter = (xTaskGetSchedulerState() != taskSCHEDULER_NOT_STARTED)
                       ? xTaskGetCurrentTaskHandle()
                       : NULL;

    /* Дожидаемся, пока буфер записи процессора дойдёт до SDRAM, и только
     * после этого отдаём кадр LTDC. Заодно упорядочивает взвод handshake. */
    __DSB();

    (void)HAL_LTDC_SetAddress_NoReload(&hLtdcHandler, (uint32_t)px_map, 0);
    __HAL_LTDC_ENABLE_IT(&hLtdcHandler, LTDC_IT_RR);
    __HAL_LTDC_VERTICAL_BLANKING_RELOAD_CONFIG(&hLtdcHandler);
}

static void flush_wait_cb(lv_display_t *disp) {
    (void)disp;

    if (flush_waiter != NULL) {
        (void)ulTaskNotifyTakeIndexed(LVGL_FLUSH_NOTIFY_INDEX, pdTRUE,
                                      pdMS_TO_TICKS(LVGL_FLUSH_TIMEOUT_MS));
        flush_waiter = NULL;
    } else {
        const uint32_t start = HAL_GetTick();
        while (!lvgl_sync && ((HAL_GetTick() - start) < LVGL_FLUSH_TIMEOUT_MS)) {
        }
    }

    lvgl_sync = false;
}

void HAL_LTDC_ReloadEventCallback(LTDC_HandleTypeDef *hltdc) {
    (void)hltdc;

    lvgl_sync = true;
    __HAL_LTDC_DISABLE_IT(&hLtdcHandler, LTDC_IT_RR);

    TaskHandle_t waiter = flush_waiter;
    if (waiter != NULL) {
        BaseType_t higher_priority_task_woken = pdFALSE;
        vTaskNotifyGiveIndexedFromISR(waiter, LVGL_FLUSH_NOTIFY_INDEX,
                                      &higher_priority_task_woken);
        portYIELD_FROM_ISR(higher_priority_task_woken);
    }
}

void LTDC_IRQHandler(void) {
    HAL_LTDC_IRQHandler(&hLtdcHandler);
}

/* DMA2D рисует LVGL. По концу передачи будим задачу отрисовки; флаги
 * сбрасываем сами, HAL для этого пути не нужен. */
void DMA2D_IRQHandler(void) {
    lv_draw_dma2d_transfer_complete_interrupt_handler();
    DMA2D->IFCR = DMA2D_IFCR_CTCIF | DMA2D_IFCR_CTEIF | DMA2D_IFCR_CCTCIF |
                  DMA2D_IFCR_CCEIF | DMA2D_IFCR_CTWIF;
}

void HAL_TIM_PeriodElapsedCallback(TIM_HandleTypeDef *htim) {
    if (htim->Instance == TIM6) {
        HAL_IncTick();
    }
}
