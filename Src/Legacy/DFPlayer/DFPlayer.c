#include "DFPlayer.h"

static void DFPlayer_SendCommand(DFPlayer *self, uint8_t cmd, uint8_t param1, uint8_t param2) {
    uint16_t checkSum = VERSION + CMD_LEN + cmd + FEEDBACK + param1 + param2;
    checkSum = 0 - checkSum;

    /**
     * Command Packet: <START> <VER> <Length> <CMD> <Feedback> <param1> <param2> <CheckSum_H> <CheckSum_L> <END>
     */
    uint8_t commandPacket[10] = {START_BYTE,
                                 VERSION,
                                 CMD_LEN,
                                 cmd,
                                 FEEDBACK,
                                 param1,
                                 param2,
                                 (uint8_t) ((checkSum >> 8) & 0xFF),
                                 (uint8_t) (checkSum & 0xFF),
                                 END_BYTE};

    HAL_UART_Transmit(self->huart, commandPacket, sizeof(commandPacket), HAL_MAX_DELAY);
}

void DFPlayer_Construct(DFPlayer *self, UART_HandleTypeDef *huart) {
    self->huart = huart;
}

void DFPlayer_Init(DFPlayer *self) {
    DFPlayer_SendCommand(self, INIT_CMD, 0x00, SOURCE_TF_Card);
}

void DFPlayer_Play(DFPlayer *self, uint8_t audio_num) {
    DFPlayer_SendCommand(self, 0x03, 0x00, audio_num);
}

void DFPlayer_SetVolume(DFPlayer *self, uint8_t volume) {
    DFPlayer_SendCommand(self, 0x06, 0x00, volume);
}

void DFPlayer_Next(DFPlayer *self) {
    DFPlayer_SendCommand(self, 0x01, 0, 0);
}

void DFPlayer_Previous(DFPlayer *self) {
    DFPlayer_SendCommand(self, 0x02, 0, 0);
}

void DFPlayer_Pause(DFPlayer *self) {
    DFPlayer_SendCommand(self, 0x0E, 0, 0);
}

void DFPlayer_Resume(DFPlayer *self) {
    DFPlayer_SendCommand(self, 0x0D, 0, 0);
}
