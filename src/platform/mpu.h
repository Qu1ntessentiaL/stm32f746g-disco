#pragma once

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Размечает области памяти для MPU.
 *
 * Атрибуты кэширования задаются до включения кэшей. SDRAM сюда не входит:
 * её регион выставляется после инициализации FMC.
 */
void MPU_Config(void);

/**
 * @brief Делает SDRAM кэшируемой в режиме write-through.
 *
 * Кадровые буферы LTDC читают память напрямую. Write-through убирает грязные
 * строки D-Cache, поэтому порт LVGL не чистит кэш перед сменой кадра.
 */
void MPU_ConfigSdram(void);

#ifdef __cplusplus
}
#endif
