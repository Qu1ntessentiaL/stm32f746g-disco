#pragma once

#include <stdint.h>

typedef enum {
    FAULT_REASON_HARDFAULT = 0,
    FAULT_REASON_MEMMANAGE,
    FAULT_REASON_BUSFAULT,
    FAULT_REASON_USAGEFAULT,
    FAULT_REASON_ERROR_HANDLER,
    FAULT_REASON_ASSERT,
    FAULT_REASON_STACK_OVERFLOW,
    FAULT_REASON_MALLOC_FAILED,
    FAULT_REASON_WATCHDOG
} FaultReason_t;

typedef struct {
    uint32_t R0;
    uint32_t R1;
    uint32_t R2;
    uint32_t R3;
    uint32_t R12;
    uint32_t Lr;
    uint32_t Pc;
    uint32_t Psr;
} FaultFrame_t;

void Interrupts_EnableFaultHandlers(void);
__attribute__((__noreturn__))
void FaultRecord_Halt(FaultReason_t reason, const FaultFrame_t *frame, const char *where);
const char *FaultReason_Name(FaultReason_t reason);
