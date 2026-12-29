#include "watchdog.h"

#include <stdbool.h>

#include "error_handler.h"
#include "fault_record.h"
#include "stm32f7xx_hal.h"

/** LSI около 32 кГц, делитель 64: один отсчёт IWDG — 2 мс. 4000 отсчётов — 8 с.
 *  Программный срок самой медленной задачи — 4 с, поэтому имя пишется
 *  раньше, чем аппаратный счётчик доходит до нуля. */
#define WATCHDOG_RELOAD 4000U

static IWDG_HandleTypeDef s_iwdg = {
    .Instance = IWDG,
    .Init.Prescaler = IWDG_PRESCALER_64,
    .Init.Reload = WATCHDOG_RELOAD,
    .Init.Window = IWDG_WINDOW_DISABLE,
};

static const uint32_t kDeadlineMs[WATCHDOG_COUNT] = {
    WATCHDOG_UI_DEADLINE_MS,
    WATCHDOG_SHELL_DEADLINE_MS,
};

static const char* const kName[WATCHDOG_COUNT] = {
    "ui",
    "shell",
};

static volatile uint32_t s_now_ms;
static volatile uint32_t s_kick_ms[WATCHDOG_COUNT];
static volatile bool s_seen[WATCHDOG_COUNT];
static volatile bool s_started;

void Watchdog_Start(void) {
    if (s_started) {
        return;
    }

    /* На точке останова IWDG иначе досчитает и сбросит плату. */
    __HAL_DBGMCU_FREEZE_IWDG();

    if (HAL_IWDG_Init(&s_iwdg) != HAL_OK) {
        Error_Handler();
    }

    s_started = true;
}

void Watchdog_Kick(WatchdogClient_t client) {
    if ((unsigned)client >= WATCHDOG_COUNT) {
        return;
    }

    s_kick_ms[client] = s_now_ms;
    s_seen[client] = true;
}

void Watchdog_OnTick(void) {
    if (!s_started) {
        return;
    }

    s_now_ms++;

    if ((s_now_ms % 100U) != 0U) {
        return;
    }

    HAL_IWDG_Refresh(&s_iwdg);

    if (s_now_ms < WATCHDOG_GRACE_MS) {
        return;
    }

    for (uint32_t id = 0; id < WATCHDOG_COUNT; id++) {
        const uint32_t age = s_seen[id] ? (s_now_ms - s_kick_ms[id]) : s_now_ms;
        if (age <= kDeadlineMs[id]) {
            continue;
        }

        FaultRecord_Halt(FAULT_REASON_WATCHDOG, NULL, kName[id]);
    }
}
