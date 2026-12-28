/* Структуру читает команда info и внешние утилиты, которые ищут её в образе.
 * В прошивку она попадает ещё и потому, что platform - OBJECT-библиотека, а
 * .fw_info в линкер-скрипте помечена KEEP: без ссылки из кода линковщик
 * выбросил бы секцию, а из статической библиотеки не подтянул бы и сам файл. */

#include "fw_info.h"

#include "mem_sections.h"

#pragma message ("FW_GIT_TAG = " FW_GIT_TAG)
#pragma message ("FW_GIT_HASH = " FW_GIT_HASH)

FW_INFO const fw_info_t fw_info = {
        .magic = FW_INFO_MAGIC,
        .tag = FW_GIT_TAG,
        .commit = FW_GIT_HASH,
};
