#ifndef DAC_DRIVER_H
#define DAC_DRIVER_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "stm32f7xx.h"

/**
 * @brief Драйвер DAC с использованием DMA
 */
typedef enum {
    DAC_WAVEFORM_SINE,
    DAC_WAVEFORM_TRIANGLE,
    DAC_WAVEFORM_SQUARE,
    DAC_WAVEFORM_SAWTOOTH,
    DAC_WAVEFORM_CUSTOM
} DacWaveformType;

typedef struct {
    DAC_HandleTypeDef *hdac;
    TIM_HandleTypeDef *htim;
    uint32_t channel;
    uint32_t *waveformBuffer;
    size_t bufferSize;
    float currentFrequency;
    DacWaveformType currentWaveform;
} DacDriver;

void DacDriver_Construct(DacDriver *self, DAC_HandleTypeDef *hdac, TIM_HandleTypeDef *htim, uint32_t channel);
void DacDriver_Destroy(DacDriver *self);

HAL_StatusTypeDef DacDriver_Init(DacDriver *self);
HAL_StatusTypeDef DacDriver_Start(DacDriver *self);
HAL_StatusTypeDef DacDriver_Stop(DacDriver *self);
HAL_StatusTypeDef DacDriver_SetValue(DacDriver *self, uint32_t value, uint32_t alignment);
HAL_StatusTypeDef DacDriver_SetVoltage(DacDriver *self, uint32_t voltage_mV, uint32_t vref_mV);

void DacDriver_WaveformStop(DacDriver *self);
HAL_StatusTypeDef DacDriver_WaveformGen(DacDriver *self, const uint32_t *waveform, size_t points,
                                        float frequency, uint32_t alignment);
HAL_StatusTypeDef DacDriver_SineWaveGen(DacDriver *self, uint32_t amplitude, uint32_t offset,
                                        float frequency, uint32_t points);
HAL_StatusTypeDef DacDriver_TriangleWaveGen(DacDriver *self, uint32_t amplitude, uint32_t offset,
                                            float frequency, uint32_t points);

#endif /* DAC_DRIVER_H */
