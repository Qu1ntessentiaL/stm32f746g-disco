/**
 * @file cmd_rtos.c
 * @brief Состояние задач FreeRTOS.
 */

#include <inttypes.h>

#include "FreeRTOS.h"
#include "shell.h"
#include "shell_cmd.h"
#include "task.h"

/** Предел перечня задач.
 *
 *  Список снимается в буфер на стеке, поэтому его размер задан заранее. Если
 *  задач окажется больше, вывод предупредит об этом - молча урезанный список
 *  создавал бы уверенность, что видно всё. */
#ifndef SHELL_DIAG_MAX_TASKS
#define SHELL_DIAG_MAX_TASKS 20
#endif

#if (configUSE_TRACE_FACILITY == 1)

static const char* TaskStateName(eTaskState state) {
    switch (state) {
        case eRunning:
            return "running";
        case eReady:
            return "ready";
        case eBlocked:
            return "blocked";
        case eSuspended:
            return "suspended";
        case eDeleted:
            return "deleted";
        case eInvalid:
        default:
            return "invalid";
    }
}

#if (configGENERATE_RUN_TIME_STATS == 1)

/** Доля в десятых долях процента, с округлением. */
static uint32_t PercentX10(uint32_t part, uint32_t total) {
    if (total == 0U) {
        return 0;
    }

    uint64_t v = (uint64_t)part * 1000ULL;
    v += (uint64_t)total / 2ULL;
    v /= (uint64_t)total;

    return (v > 1000ULL) ? 1000U : (uint32_t)v;
}

static void SortByRuntime(TaskStatus_t* pTasks, UBaseType_t count) {
    /* Вставками: задач два десятка, порядок предсказуем, память не нужна. */
    for (UBaseType_t i = 1; i < count; i++) {
        const TaskStatus_t key = pTasks[i];
        UBaseType_t j          = i;

        while (j > 0U && pTasks[j - 1U].ulRunTimeCounter < key.ulRunTimeCounter) {
            pTasks[j] = pTasks[j - 1U];
            j--;
        }

        pTasks[j] = key;
    }
}

#endif /* configGENERATE_RUN_TIME_STATS */

static WSH_SHELL_RET_STATE_t TasksShow(const ShellArg_t* pcArg) {
    (void)pcArg;

    TaskStatus_t tasks[SHELL_DIAG_MAX_TASKS];
    uint32_t totalRunTime = 0;

    const UBaseType_t present = uxTaskGetNumberOfTasks();
    const UBaseType_t shown =
        uxTaskGetSystemState(tasks, (UBaseType_t)SHELL_DIAG_MAX_TASKS, &totalRunTime);

#if (configGENERATE_RUN_TIME_STATS == 1)
    SortByRuntime(tasks, shown);
#endif

    if (Shell_IsMachineMode()) {
        WSH_SHELL_PRINT("tasks.present=%" PRIu32 "\r\n", (uint32_t)present);
        WSH_SHELL_PRINT("tasks.shown=%" PRIu32 "\r\n", (uint32_t)shown);
        WSH_SHELL_PRINT("tasks.truncated=%s\r\n", (present > shown) ? "true" : "false");
    } else {
        WSH_SHELL_PRINT_INFO("%-16s %-10s %6s %5s %5s\r\n", "Name", "State", "Stack", "Prio", "CPU%");
    }

    for (UBaseType_t i = 0; i < shown; i++) {
        /* usStackHighWaterMark на Cortex-M считается в словах: в байтах
         * цифра понятнее, потому что размеры стеков задаются тоже в байтах. */
        const uint32_t headroom = (uint32_t)tasks[i].usStackHighWaterMark * sizeof(StackType_t);

        if (Shell_IsMachineMode()) {
            WSH_SHELL_PRINT("task.%" PRIu32 ".name=%s\r\n", (uint32_t)i,
                            tasks[i].pcTaskName ? tasks[i].pcTaskName : "?");
            WSH_SHELL_PRINT("task.%" PRIu32 ".state=%s\r\n", (uint32_t)i,
                            TaskStateName(tasks[i].eCurrentState));
            WSH_SHELL_PRINT("task.%" PRIu32 ".stack_headroom_bytes=%" PRIu32 "\r\n",
                            (uint32_t)i, headroom);
            WSH_SHELL_PRINT("task.%" PRIu32 ".priority=%" PRIu32 "\r\n", (uint32_t)i,
                            (uint32_t)tasks[i].uxCurrentPriority);
        } else {
            WSH_SHELL_PRINT_INFO("%-16s %-10s %5" PRIu32 "B %5" PRIu32 " ",
                                 tasks[i].pcTaskName ? tasks[i].pcTaskName : "?",
                                 TaskStateName(tasks[i].eCurrentState), headroom,
                                 (uint32_t)tasks[i].uxCurrentPriority);
        }

#if (configGENERATE_RUN_TIME_STATS == 1)
        const uint32_t p10 = PercentX10(tasks[i].ulRunTimeCounter, totalRunTime);
        if (Shell_IsMachineMode()) {
            WSH_SHELL_PRINT("task.%" PRIu32 ".cpu_percent_x10=%" PRIu32 "\r\n",
                            (uint32_t)i, p10);
        } else {
            WSH_SHELL_PRINT_INFO("%3" PRIu32 ".%" PRIu32 "\r\n", p10 / 10U, p10 % 10U);
        }
#else
        if (Shell_IsMachineMode()) {
            WSH_SHELL_PRINT("task.%" PRIu32 ".cpu_percent_x10=unavailable\r\n", (uint32_t)i);
        } else {
            WSH_SHELL_PRINT_INFO("    -\r\n");
        }
#endif
    }

    if (!Shell_IsMachineMode()) {
        WSH_SHELL_PRINT_INFO("Stack column is unused headroom: the least ever left free\r\n");
    }

    if (present > shown) {
        if (!Shell_IsMachineMode()) {
            WSH_SHELL_PRINT_ERR("List truncated: %" PRIu32 " tasks exist, %" PRIu32
                                " shown; raise SHELL_DIAG_MAX_TASKS\r\n",
                                (uint32_t)present, (uint32_t)shown);
        }
    }

    return WSH_SHELL_RET_STATE_SUCCESS;
}

#else /* configUSE_TRACE_FACILITY */

static WSH_SHELL_RET_STATE_t TasksShow(const ShellArg_t* pcArg) {
    (void)pcArg;

    if (Shell_IsMachineMode()) {
        WSH_SHELL_PRINT("error=trace_facility_disabled\r\n");
    } else {
        WSH_SHELL_PRINT_ERR("Task list needs configUSE_TRACE_FACILITY=1\r\n");
    }

    return WSH_SHELL_RET_STATE_ERROR;
}

#endif /* configUSE_TRACE_FACILITY */

/* clang-format off */
#define CMD_TASKS_OPTS(X)                                                            \
    X(WSH_SHELL_OPT_NO(WSH_SHELL_OPT_ACCESS_READ,                                    \
                       "List tasks: state, free stack and CPU share"),                \
      TasksShow)
/* clang-format on */

SHELL_COMMAND(tasks, WSH_SHELL_CMD_GROUP_USER, "Task state, free stack and CPU share",
              CMD_TASKS_OPTS);
