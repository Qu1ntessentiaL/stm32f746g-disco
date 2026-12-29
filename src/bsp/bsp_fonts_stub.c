#include "fonts.h"

/* UI рисует LVGL. BSP LCD при init только запоминает указатель на шрифт,
 * поэтому вместо Font24_Table достаточно пустой заглушки. */
static const uint8_t s_stub_table[1] = {0};

sFONT Font24 = {
    .table = s_stub_table,
    .Width = 1,
    .Height = 1,
};
