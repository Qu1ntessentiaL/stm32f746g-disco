#include "tasks.h"
#include "led_task.h"
#include "ui_task.h"

void Tasks_Create(void) {
    UiTask_Create();
    LedTask_Create();
}
