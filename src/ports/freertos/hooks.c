#include "FreeRTOS.h"
#include "task.h"
#include "fault_record.h"
#include "watchdog.h"

__attribute__((__noreturn__))
void FreeRTOS_AssertCalled(const char *pcFile, int line) {
    taskDISABLE_INTERRUPTS();
    const FaultFrame_t frame = {.R0 = (uint32_t)line};
    FaultRecord_Halt(FAULT_REASON_ASSERT, &frame, pcFile);
}

void vApplicationStackOverflowHook(TaskHandle_t xTask, char *pcTaskName) {
    (void)xTask;
    taskDISABLE_INTERRUPTS();
    FaultRecord_Halt(FAULT_REASON_STACK_OVERFLOW, NULL, pcTaskName);
}

void vApplicationMallocFailedHook(void) {
    taskDISABLE_INTERRUPTS();
    FaultRecord_Halt(FAULT_REASON_MALLOC_FAILED, NULL, NULL);
}

void vApplicationIdleHook(void) {}

void vApplicationTickHook(void) {
    Watchdog_OnTick();
}
