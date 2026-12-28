#pragma once

#include <stdint.h>
#include "shell_log.h"

void EventLog_Push(ShellLog_Level_t level, const char *tag, const char *text);
void EventLog_Flush(void);
uint32_t EventLog_Dropped(void);
