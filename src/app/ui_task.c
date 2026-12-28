#include "ui_task.h"

#include "error_handler.h"
#include "freertos_defs.h"
#include "lvgl.h"
#include "ui.h"
#include "watchdog.h"

#define UI_TASK_STACK_SIZE 4096U
#define UI_TASK_PRIORITY   5U

static StaticTask_t ui_task_tcb;
static StackType_t ui_task_stack[UI_TASK_STACK_SIZE];

static void UiTask_Run(void *argument) {
    (void)argument;
    for (;;) {
        Watchdog_Kick(WATCHDOG_UI);
        lv_timer_handler();
        ui_tick();
        vTaskDelay(pdMS_TO_TICKS(5));
    }
}

void UiTask_Create(void) {
    if (xTaskCreateStatic(UiTask_Run, "ui", UI_TASK_STACK_SIZE, NULL, UI_TASK_PRIORITY,
                          ui_task_stack, &ui_task_tcb) == NULL) {
        Error_Handler();
    }
}
