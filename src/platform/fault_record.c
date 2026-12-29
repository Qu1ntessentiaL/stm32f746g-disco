#include "fault_record.h"

#include "stm32f7xx.h"

void Interrupts_EnableFaultHandlers(void) {
    SCB->SHCSR |= SCB_SHCSR_MEMFAULTENA_Msk | SCB_SHCSR_BUSFAULTENA_Msk |
                  SCB_SHCSR_USGFAULTENA_Msk;
}

const char *FaultReason_Name(FaultReason_t reason) {
    switch (reason) {
        case FAULT_REASON_HARDFAULT: return "HardFault";
        case FAULT_REASON_MEMMANAGE: return "MemManage";
        case FAULT_REASON_BUSFAULT: return "BusFault";
        case FAULT_REASON_USAGEFAULT: return "UsageFault";
        case FAULT_REASON_ERROR_HANDLER: return "Error_Handler";
        case FAULT_REASON_ASSERT: return "assert";
        case FAULT_REASON_STACK_OVERFLOW: return "stack overflow";
        case FAULT_REASON_MALLOC_FAILED: return "malloc failed";
        case FAULT_REASON_WATCHDOG: return "watchdog";
        default: return "unknown";
    }
}

void FaultRecord_Halt(FaultReason_t reason, const FaultFrame_t *frame, const char *where) {
    (void)reason;
    (void)frame;
    (void)where;
    __disable_irq();
    while (1) {
        __NOP();
    }
}
