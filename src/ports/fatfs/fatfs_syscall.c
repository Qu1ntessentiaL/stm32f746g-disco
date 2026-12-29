#include "ff.h"

#include <stdlib.h>

#if _USE_LFN == 3
void *ff_memalloc(UINT msize) {
    return malloc(msize);
}

void ff_memfree(void *mblock) {
    free(mblock);
}
#endif

#if _FS_REENTRANT

#include "FreeRTOS.h"
#include "semphr.h"
#include "task.h"

int ff_cre_syncobj(BYTE vol, _SYNC_t *sobj) {
    (void)vol;
    *sobj = xSemaphoreCreateMutex();
    return (*sobj != NULL) ? 1 : 0;
}

int ff_del_syncobj(_SYNC_t sobj) {
    if (sobj != NULL) {
        vSemaphoreDelete(sobj);
    }
    return 1;
}

int ff_req_grant(_SYNC_t sobj) {
    /* f_mount() на старте идёт до планировщика: ждать мьютекс ещё некому. */
    if (xTaskGetSchedulerState() != taskSCHEDULER_RUNNING) {
        return 1;
    }

    return (xSemaphoreTake(sobj, _FS_TIMEOUT) == pdTRUE) ? 1 : 0;
}

void ff_rel_grant(_SYNC_t sobj) {
    if (xTaskGetSchedulerState() != taskSCHEDULER_RUNNING) {
        return;
    }

    (void)xSemaphoreGive(sobj);
}

#endif
