#pragma once

typedef enum {
    WATCHDOG_UI = 0,
    WATCHDOG_SHELL
} WatchdogClient_t;

void Watchdog_Start(void);
void Watchdog_Kick(WatchdogClient_t client);
void Watchdog_OnTick(void);
