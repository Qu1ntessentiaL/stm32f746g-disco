#include "error_handler.h"

#include <stddef.h>

#include "fault_record.h"

void Error_Handler(void) {
    const FaultFrame_t frame = {.Pc = (uint32_t)__builtin_return_address(0)};
    FaultRecord_Halt(FAULT_REASON_ERROR_HANDLER, &frame, NULL);
}

#ifdef USE_FULL_ASSERT
void assert_failed(uint8_t *file, uint32_t line) {
    const FaultFrame_t frame = {.R0 = line,
                                .Pc = (uint32_t)__builtin_return_address(0)};
    FaultRecord_Halt(FAULT_REASON_ASSERT, &frame, (const char *)file);
}
#endif
