#include "shell_uptime.h"

#include <stdbool.h>
#include <stdio.h>

#include "FreeRTOS.h"
#include "task.h"

uint32_t Shell_UptimeMs(void) {
    return xTaskGetTickCount() * portTICK_PERIOD_MS;
}

void Shell_UptimeFormat(char* buffer, size_t buffer_size, bool with_ms) {
    if (buffer == NULL || buffer_size == 0U) {
        return;
    }

    const uint32_t uptime_ms = Shell_UptimeMs();
    const uint32_t total_seconds = uptime_ms / 1000U;
    const uint32_t days = total_seconds / 86400U;
    const uint32_t hours = (total_seconds % 86400U) / 3600U;
    const uint32_t minutes = (total_seconds % 3600U) / 60U;
    const uint32_t seconds = total_seconds % 60U;

    if (with_ms) {
        const uint32_t ms = uptime_ms % 1000U;
        if (days > 0U) {
            snprintf(buffer, buffer_size, "%lud %02lu:%02lu:%02lu.%03lu",
                     (unsigned long)days,
                     (unsigned long)hours,
                     (unsigned long)minutes,
                     (unsigned long)seconds,
                     (unsigned long)ms);
        } else {
            snprintf(buffer, buffer_size, "%02lu:%02lu:%02lu.%03lu",
                     (unsigned long)hours,
                     (unsigned long)minutes,
                     (unsigned long)seconds,
                     (unsigned long)ms);
        }
    } else {
        if (days > 0U) {
            snprintf(buffer, buffer_size, "%lud %02lu:%02lu:%02lu",
                     (unsigned long)days,
                     (unsigned long)hours,
                     (unsigned long)minutes,
                     (unsigned long)seconds);
        } else {
            snprintf(buffer, buffer_size, "%02lu:%02lu:%02lu",
                     (unsigned long)hours,
                     (unsigned long)minutes,
                     (unsigned long)seconds);
        }
    }
}
