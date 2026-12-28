#include "interrupts.h"

#include <stddef.h>

#include "fault_record.h"
#include "stm32f7xx.h"

#define FAULT_VECTOR(vector, c_handler, reason)                                   \
    __attribute__((__noreturn__)) void c_handler(const FaultFrame_t *frame) {      \
        FaultRecord_Halt((reason), frame, NULL);                                   \
    }                                                                              \
    __attribute__((naked)) void vector(void) {                                     \
        __asm volatile(                                                            \
            "TST LR, #4\n"                                                         \
            "ITE EQ\n"                                                             \
            "MRSEQ R0, MSP\n"                                                      \
            "MRSNE R0, PSP\n"                                                      \
            "B " #c_handler "\n");                                                 \
    }

FAULT_VECTOR(HardFault_Handler, HardFault_Handler_C, FAULT_REASON_HARDFAULT)
FAULT_VECTOR(MemManage_Handler, MemManage_Handler_C, FAULT_REASON_MEMMANAGE)
FAULT_VECTOR(BusFault_Handler, BusFault_Handler_C, FAULT_REASON_BUSFAULT)
FAULT_VECTOR(UsageFault_Handler, UsageFault_Handler_C, FAULT_REASON_USAGEFAULT)

void NMI_Handler(void) {
    FaultRecord_Halt(FAULT_REASON_HARDFAULT, NULL, "NMI");
}

void DebugMon_Handler(void) {}
