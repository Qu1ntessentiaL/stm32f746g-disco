#pragma once

/** Сборный заголовок ядра FreeRTOS: избавляет прикладной код от необходимости
 *  помнить, в каком из файлов ядра объявлен нужный примитив. Порядок важен -
 *  FreeRTOS.h должен идти первым, остальные заголовки на него опираются. */

#include "FreeRTOS.h"
#include "task.h"
#include "queue.h"
#include "semphr.h"
#include "timers.h"
