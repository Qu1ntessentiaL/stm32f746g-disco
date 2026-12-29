#include "led_task.h"

#include "error_handler.h"
#include "freertos_defs.h"
#include "mem_sections.h"
#include "stm32746g_discovery.h"

#define LED_TASK_STACK_SIZE 256U
#define LED_TASK_PRIORITY   2U
#define LED_TASK_PERIOD_MS  500U

static StaticTask_t led_task_tcb;
static StackType_t led_task_stack[LED_TASK_STACK_SIZE] DTCM_BSS;

static void LedTask_Run(void *argument) {
    (void)argument;
    for (;;) {
        BSP_LED_Toggle(LED_GREEN);
        vTaskDelay(pdMS_TO_TICKS(LED_TASK_PERIOD_MS));
    }
}

void LedTask_Create(void) {
    if (xTaskCreateStatic(LedTask_Run, "led", LED_TASK_STACK_SIZE, NULL, LED_TASK_PRIORITY,
                          led_task_stack, &led_task_tcb) == NULL) {
        Error_Handler();
    }
}
