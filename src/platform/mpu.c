#include "mpu.h"

#include "stm32f7xx_hal.h"

#define SDRAM_DEVICE_ADDR 0xC0000000UL

void MPU_Config(void) {
    MPU_Region_InitTypeDef mpu = {0};

    HAL_MPU_Disable();

    /* Flash: кэш инструкций и констант. */
    mpu.Enable = MPU_REGION_ENABLE;
    mpu.Number = MPU_REGION_NUMBER0;
    mpu.BaseAddress = 0x08000000;
    mpu.Size = MPU_REGION_SIZE_1MB;
    mpu.SubRegionDisable = 0x0;
    mpu.TypeExtField = MPU_TEX_LEVEL0;
    mpu.AccessPermission = MPU_REGION_FULL_ACCESS;
    mpu.DisableExec = MPU_INSTRUCTION_ACCESS_ENABLE;
    mpu.IsShareable = MPU_ACCESS_NOT_SHAREABLE;
    mpu.IsCacheable = MPU_ACCESS_CACHEABLE;
    mpu.IsBufferable = MPU_ACCESS_NOT_BUFFERABLE;
    HAL_MPU_ConfigRegion(&mpu);

    /* DTCM: обычная память без кэша. TEX=1, иначе получится Strongly-ordered. */
    mpu = (MPU_Region_InitTypeDef){0};
    mpu.Enable = MPU_REGION_ENABLE;
    mpu.Number = MPU_REGION_NUMBER1;
    mpu.BaseAddress = 0x20000000;
    mpu.Size = MPU_REGION_SIZE_64KB;
    mpu.SubRegionDisable = 0x0;
    mpu.TypeExtField = MPU_TEX_LEVEL1;
    mpu.AccessPermission = MPU_REGION_FULL_ACCESS;
    mpu.DisableExec = MPU_INSTRUCTION_ACCESS_DISABLE;
    mpu.IsShareable = MPU_ACCESS_NOT_SHAREABLE;
    mpu.IsCacheable = MPU_ACCESS_NOT_CACHEABLE;
    mpu.IsBufferable = MPU_ACCESS_NOT_BUFFERABLE;
    HAL_MPU_ConfigRegion(&mpu);

    /* SRAM1 + SRAM2: 256 КБ с 0x20010000. */
    mpu = (MPU_Region_InitTypeDef){0};
    mpu.Enable = MPU_REGION_ENABLE;
    mpu.Number = MPU_REGION_NUMBER2;
    mpu.BaseAddress = 0x20010000;
    mpu.Size = MPU_REGION_SIZE_256KB;
    mpu.SubRegionDisable = 0x0;
    mpu.TypeExtField = MPU_TEX_LEVEL0;
    mpu.AccessPermission = MPU_REGION_FULL_ACCESS;
    mpu.DisableExec = MPU_INSTRUCTION_ACCESS_DISABLE;
    mpu.IsShareable = MPU_ACCESS_NOT_SHAREABLE;
    mpu.IsCacheable = MPU_ACCESS_CACHEABLE;
    mpu.IsBufferable = MPU_ACCESS_BUFFERABLE;
    HAL_MPU_ConfigRegion(&mpu);

    /* Периферия: device, shareable, без кэша. */
    mpu = (MPU_Region_InitTypeDef){0};
    mpu.Enable = MPU_REGION_ENABLE;
    mpu.Number = MPU_REGION_NUMBER3;
    mpu.BaseAddress = 0x40000000;
    mpu.Size = MPU_REGION_SIZE_512MB;
    mpu.SubRegionDisable = 0x0;
    mpu.TypeExtField = MPU_TEX_LEVEL0;
    mpu.AccessPermission = MPU_REGION_FULL_ACCESS;
    mpu.DisableExec = MPU_INSTRUCTION_ACCESS_DISABLE;
    mpu.IsShareable = MPU_ACCESS_SHAREABLE;
    mpu.IsCacheable = MPU_ACCESS_NOT_CACHEABLE;
    mpu.IsBufferable = MPU_ACCESS_NOT_BUFFERABLE;
    HAL_MPU_ConfigRegion(&mpu);

    HAL_MPU_Enable(MPU_PRIVILEGED_DEFAULT);
}

void MPU_ConfigSdram(void) {
    MPU_Region_InitTypeDef mpu = {0};

    /* Смена атрибутов при живом D-Cache оставила бы в кэше строки со старыми
     * правилами. Сначала выгружаем их, потом переразмечаем SDRAM. */
    SCB_CleanInvalidateDCache();
    HAL_MPU_Disable();

    mpu.Enable = MPU_REGION_ENABLE;
    mpu.Number = MPU_REGION_NUMBER4;
    mpu.BaseAddress = SDRAM_DEVICE_ADDR;
    mpu.Size = MPU_REGION_SIZE_8MB;
    mpu.SubRegionDisable = 0x0;
    /* TEX=0, C=1, B=0: normal, write-through, без write-allocate. */
    mpu.TypeExtField = MPU_TEX_LEVEL0;
    mpu.AccessPermission = MPU_REGION_FULL_ACCESS;
    mpu.DisableExec = MPU_INSTRUCTION_ACCESS_DISABLE;
    mpu.IsShareable = MPU_ACCESS_NOT_SHAREABLE;
    mpu.IsCacheable = MPU_ACCESS_CACHEABLE;
    mpu.IsBufferable = MPU_ACCESS_NOT_BUFFERABLE;
    HAL_MPU_ConfigRegion(&mpu);

    HAL_MPU_Enable(MPU_PRIVILEGED_DEFAULT);
    __DSB();
    __ISB();
}
