#ifndef DFPLAYER_H
#define DFPLAYER_H

#include "stm32f7xx.h"

#define START_BYTE     0x7E
#define VERSION        0xFF
#define CMD_LEN        0x06
#define FEEDBACK       0x00
#define SOURCE_TF_Card 0x02
#define END_BYTE       0xEF
#define INIT_CMD       0x3F

typedef struct {
    UART_HandleTypeDef *huart;
} DFPlayer;

void DFPlayer_Construct(DFPlayer *self, UART_HandleTypeDef *huart);
void DFPlayer_Init(DFPlayer *self);
void DFPlayer_SetVolume(DFPlayer *self, uint8_t volume);
void DFPlayer_Play(DFPlayer *self, uint8_t audio_num);
void DFPlayer_Next(DFPlayer *self);
void DFPlayer_Pause(DFPlayer *self);
void DFPlayer_Previous(DFPlayer *self);
void DFPlayer_Resume(DFPlayer *self);

#endif /* DFPLAYER_H */
