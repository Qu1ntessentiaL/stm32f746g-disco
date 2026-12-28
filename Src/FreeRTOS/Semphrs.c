#include "FreeRTOS.h"
#include "semphr.h"
#include "uart_log.h"

SemaphoreHandle_t twiSemaphore = NULL;
static StaticSemaphore_t twiSemaphoreBuffer;

void SemphrsInit(void) {
    twiSemaphore = xSemaphoreCreateBinaryStatic(&twiSemaphoreBuffer);

    if (twiSemaphore == NULL) {
        print_log(ERROR_LOG, "Error creating twiSemaphore\n\r");
    }
}
