#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

uint32_t Shell_UptimeMs(void);
void Shell_UptimeFormat(char* buffer, size_t buffer_size, bool with_ms);

#ifdef __cplusplus
}
#endif
