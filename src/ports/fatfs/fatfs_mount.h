#pragma once

#include <stdbool.h>
#include "ff.h"

FRESULT FatFs_Init(void);
FRESULT FatFs_LastError(void);
bool FatFs_IsMounted(void);
const char *FatFs_ResultString(FRESULT result);
