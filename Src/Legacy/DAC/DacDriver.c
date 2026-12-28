#include "DacDriver.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

void DacDriver_Construct(DacDriver *self, DAC_HandleTypeDef *hdac, TIM_HandleTypeDef *htim, uint32_t channel) {
    self->hdac = hdac;
    self->htim = htim;
    self->channel = channel;
    self->waveformBuffer = NULL;
    self->bufferSize = 0;
    self->currentFrequency = 0.0f;
    self->currentWaveform = DAC_WAVEFORM_CUSTOM;
}

void DacDriver_Destroy(DacDriver *self) {
    DacDriver_WaveformStop(self);
    if (self->waveformBuffer != NULL) {
        free(self->waveformBuffer);
        self->waveformBuffer = NULL;
        self->bufferSize = 0;
    }
}

HAL_StatusTypeDef DacDriver_Init(DacDriver *self) {
    return HAL_DAC_Init(self->hdac);
}

HAL_StatusTypeDef DacDriver_Start(DacDriver *self) {
    return HAL_DAC_Start(self->hdac, self->channel);
}

HAL_StatusTypeDef DacDriver_Stop(DacDriver *self) {
    return HAL_DAC_Stop(self->hdac, self->channel);
}

HAL_StatusTypeDef DacDriver_SetValue(DacDriver *self, uint32_t value, uint32_t alignment) {
    if (value > 0xFFF) {
        value = 0xFFF;
    }
    return HAL_DAC_SetValue(self->hdac, self->channel, alignment, value);
}

HAL_StatusTypeDef DacDriver_SetVoltage(DacDriver *self, uint32_t voltage_mV, uint32_t vref_mV) {
    uint32_t value = (voltage_mV * 4095) / vref_mV;
    return DacDriver_SetValue(self, value, DAC_ALIGN_12B_R);
}

void DacDriver_WaveformStop(DacDriver *self) {
    HAL_TIM_Base_Stop(self->htim);
    HAL_DAC_Stop_DMA(self->hdac, self->channel);
}

static void DacDriver_BufferDelete(DacDriver *self) {
    if (self->waveformBuffer != NULL) {
        free(self->waveformBuffer);
        self->waveformBuffer = NULL;
        self->bufferSize = 0;
    }
}

static bool DacDriver_TimerConfigForFreq(DacDriver *self, float frequency, uint32_t points) {
    if (frequency <= 0 || points == 0 || self->htim == NULL) {
        return false;
    }

    float updateFrequency = frequency * points;

    uint32_t timerClock = HAL_RCC_GetPCLK1Freq();
    if (self->htim->Instance == TIM1 || self->htim->Instance == TIM8 ||
        self->htim->Instance == TIM9 || self->htim->Instance == TIM10 ||
        self->htim->Instance == TIM11) {
        timerClock = HAL_RCC_GetPCLK2Freq();
    }

    uint32_t prescaler = 0;
    uint32_t period = (uint32_t) (timerClock / updateFrequency) - 1;

    if (period > 0xFFFF) {
        prescaler = period / 0xFFFF;
        period = (timerClock / (updateFrequency * (prescaler + 1))) - 1;
    }

    self->htim->Init.Prescaler = prescaler;
    self->htim->Init.Period = period;
    self->htim->Init.CounterMode = TIM_COUNTERMODE_UP;

    if (HAL_TIM_Base_Init(self->htim) != HAL_OK) {
        return false;
    }

    HAL_DACEx_SetConfigSignal(self->hdac, DAC_TRIGGER_T6_TRGO);

    return true;
}

HAL_StatusTypeDef DacDriver_WaveformGen(DacDriver *self, const uint32_t *waveform, size_t points,
                                        float frequency, uint32_t alignment) {
    DacDriver_WaveformStop(self);

    if (waveform == NULL || points == 0 || frequency <= 0.0f) {
        return HAL_ERROR;
    }

    DacDriver_BufferDelete(self);
    self->bufferSize = points;
    self->waveformBuffer = (uint32_t *) malloc(self->bufferSize * sizeof(uint32_t));
    if (self->waveformBuffer == NULL) {
        self->bufferSize = 0;
        return HAL_ERROR;
    }

    for (size_t i = 0; i < self->bufferSize; i++) {
        self->waveformBuffer[i] = waveform[i] > 4095 ? 4095 : waveform[i];
    }

    if (!DacDriver_TimerConfigForFreq(self, frequency, (uint32_t) self->bufferSize)) {
        DacDriver_BufferDelete(self);
        return HAL_ERROR;
    }

    self->currentFrequency = frequency;
    self->currentWaveform = DAC_WAVEFORM_CUSTOM;

    HAL_StatusTypeDef status = HAL_DAC_Start_DMA(self->hdac,
                                                 self->channel,
                                                 self->waveformBuffer,
                                                 self->bufferSize,
                                                 alignment);
    if (status != HAL_OK) {
        DacDriver_BufferDelete(self);
        return status;
    }

    return HAL_TIM_Base_Start(self->htim);
}

HAL_StatusTypeDef DacDriver_SineWaveGen(DacDriver *self, uint32_t amplitude, uint32_t offset,
                                        float frequency, uint32_t points) {
    if (points == 0) {
        return HAL_ERROR;
    }

    uint32_t *waveform = (uint32_t *) malloc(points * sizeof(uint32_t));
    if (waveform == NULL) {
        return HAL_ERROR;
    }

    for (uint32_t i = 0; i < points; i++) {
        float angle = 2.0f * (float) M_PI * i / points;
        float value = offset + amplitude * sinf(angle);
        waveform[i] = ((uint32_t) value) & 0xFFF;
    }

    HAL_StatusTypeDef status = DacDriver_WaveformGen(self, waveform, points, frequency, DAC_ALIGN_12B_R);
    free(waveform);
    return status;
}

HAL_StatusTypeDef DacDriver_TriangleWaveGen(DacDriver *self, uint32_t amplitude, uint32_t offset,
                                            float frequency, uint32_t points) {
    (void) self;
    (void) amplitude;
    (void) offset;
    (void) frequency;
    (void) points;
    return HAL_BUSY;
}
