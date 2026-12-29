#include <stdbool.h>
#include <stdint.h>

#include "ui_task.h"

#include "error_handler.h"
#include "freertos_defs.h"
#include "lvgl.h"
#include "mem_sections.h"
#include "ui.h"
#include "watchdog.h"

#define UI_TASK_STACK_SIZE 2048U
#define UI_TASK_PRIORITY   5U

/** Максимальный сон задачи, мс. Ограничивает паузу, которую запросил LVGL,
 *  чтобы касания и таймеры библиотеки не ждали статичный экран. */
#define UI_TASK_MAX_SLEEP_MS 10U

static StaticTask_t ui_task_tcb;
static StackType_t ui_task_stack[UI_TASK_STACK_SIZE] DTCM_BSS;

static void UiTask_Run(void *argument) {
    (void)argument;
    for (;;) {
        Watchdog_Kick(WATCHDOG_UI);

        /* lv_timer_handler() возвращает время до ближайшего таймера LVGL.
         * Сон ровно на него держит отрисовку в такт с VSYNC и не тратит
         * такты на пустые проходы: внутри обработчика задача уже ждёт
         * события LTDC. */
        uint32_t idle_ms = lv_timer_handler();
        ui_tick();

        if (idle_ms > UI_TASK_MAX_SLEEP_MS) {
            idle_ms = UI_TASK_MAX_SLEEP_MS;
        }

        vTaskDelay(pdMS_TO_TICKS(idle_ms == 0U ? 1U : idle_ms));
    }
}

void UiTask_Create(void) {
    if (xTaskCreateStatic(UiTask_Run, "ui", UI_TASK_STACK_SIZE, NULL, UI_TASK_PRIORITY,
                          ui_task_stack, &ui_task_tcb) == NULL) {
        Error_Handler();
    }
}
