#pragma once

typedef enum {
    WATCHDOG_UI = 0,
    WATCHDOG_SHELL,
    WATCHDOG_COUNT
} WatchdogClient_t;

#define WATCHDOG_UI_DEADLINE_MS 2000U
#define WATCHDOG_SHELL_DEADLINE_MS 4000U
#define WATCHDOG_GRACE_MS 5000U

void Watchdog_Start(void);
void Watchdog_Kick(WatchdogClient_t client);
void Watchdog_OnTick(void);
