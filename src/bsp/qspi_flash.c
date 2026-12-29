#include "qspi_flash.h"

#include <string.h>

#include "stm32f7xx_hal.h"

#define QSPI_TIMEOUT_CMD_MS 500U
#define QSPI_RESET_WAIT_MS 1U

/* HCLK 216 МГц. Для JEDEC и статуса шина медленнее, в map - 108 МГц. */
#define QSPI_PRESCALER_CONFIG 3U
#define QSPI_PRESCALER_MAPPED 1U

#define W25Q_CMD_WRITE_ENABLE 0x06U
#define W25Q_CMD_READ_STATUS1 0x05U
#define W25Q_CMD_READ_STATUS2 0x35U
#define W25Q_CMD_WRITE_STATUS2 0x31U
#define W25Q_CMD_READ_JEDEC 0x9FU
#define W25Q_CMD_ENABLE_RESET 0x66U
#define W25Q_CMD_RESET 0x99U
#define W25Q_CMD_FAST_READ_QUAD_IO 0xEBU

#define W25Q_SR1_BUSY 0x01U
#define W25Q_SR2_QE 0x02U

#define W25Q_MFG_WINBOND 0xEFU
#define W25Q_CAP_128MBIT 0x18U

static QSPI_HandleTypeDef s_hqspi;
static QspiFlashId_t s_id;
static uint32_t s_last_hal;
static const char* s_last_step = "idle";
static bool s_ready;
static bool s_mapped;
static bool s_busy;

static void NoteStep(const char* step) {
    s_last_step = step;
}

static void Recover(void) {
    (void)HAL_QSPI_Abort(&s_hqspi);
    s_hqspi.State = HAL_QSPI_STATE_READY;
}

static bool HalOk(HAL_StatusTypeDef status) {
    if (status == HAL_OK) {
        return true;
    }

    s_last_hal = s_hqspi.ErrorCode;
    Recover();
    return false;
}

static void GpioAf(GPIO_TypeDef* port, uint32_t pins, uint8_t af, uint32_t pull) {
    GPIO_InitTypeDef gpio = {0};

    gpio.Pin = pins;
    gpio.Mode = GPIO_MODE_AF_PP;
    gpio.Pull = pull;
    gpio.Speed = GPIO_SPEED_FREQ_VERY_HIGH;
    gpio.Alternate = af;
    HAL_GPIO_Init(port, &gpio);
}

void HAL_QSPI_MspInit(QSPI_HandleTypeDef* hqspi) {
    if (hqspi->Instance != QUADSPI) {
        return;
    }

    __HAL_RCC_QSPI_CLK_ENABLE();
    __HAL_RCC_QSPI_FORCE_RESET();
    __HAL_RCC_QSPI_RELEASE_RESET();

    __HAL_RCC_GPIOB_CLK_ENABLE();
    __HAL_RCC_GPIOD_CLK_ENABLE();
    __HAL_RCC_GPIOE_CLK_ENABLE();

    /* STM32F746G-DISCO: CLK PB2, NCS PB6, IO0 PD11, IO1 PD12, IO2 PE2, IO3 PD13. */
    GpioAf(GPIOB, GPIO_PIN_2, GPIO_AF9_QUADSPI, GPIO_NOPULL);
    GpioAf(GPIOB, GPIO_PIN_6, GPIO_AF10_QUADSPI, GPIO_PULLUP);
    GpioAf(GPIOD, GPIO_PIN_11 | GPIO_PIN_12 | GPIO_PIN_13, GPIO_AF9_QUADSPI, GPIO_NOPULL);
    GpioAf(GPIOE, GPIO_PIN_2, GPIO_AF9_QUADSPI, GPIO_NOPULL);
}

void HAL_QSPI_MspDeInit(QSPI_HandleTypeDef* hqspi) {
    if (hqspi->Instance != QUADSPI) {
        return;
    }

    HAL_GPIO_DeInit(GPIOB, GPIO_PIN_2 | GPIO_PIN_6);
    HAL_GPIO_DeInit(GPIOD, GPIO_PIN_11 | GPIO_PIN_12 | GPIO_PIN_13);
    HAL_GPIO_DeInit(GPIOE, GPIO_PIN_2);

    __HAL_RCC_QSPI_FORCE_RESET();
    __HAL_RCC_QSPI_RELEASE_RESET();
    __HAL_RCC_QSPI_CLK_DISABLE();
}

static bool WaitIdle(void) {
    const uint32_t start = HAL_GetTick();

    while (__HAL_QSPI_GET_FLAG(&s_hqspi, QSPI_FLAG_BUSY) != RESET) {
        if ((HAL_GetTick() - start) > QSPI_TIMEOUT_CMD_MS) {
            return false;
        }
    }

    return true;
}

static bool ApplyClock(uint32_t prescaler, uint32_t sample_shift) {
    if (!WaitIdle()) {
        s_last_hal = HAL_QSPI_ERROR_TIMEOUT;
        Recover();
        return false;
    }

    MODIFY_REG(s_hqspi.Instance->CR, QUADSPI_CR_PRESCALER | QUADSPI_CR_SSHIFT,
               (prescaler << QUADSPI_CR_PRESCALER_Pos) | sample_shift);
    s_hqspi.Init.ClockPrescaler = prescaler;
    s_hqspi.Init.SampleShifting = sample_shift;
    return true;
}

static void FillCmd(QSPI_CommandTypeDef* cmd, uint8_t instruction, uint32_t instructionMode,
                    uint32_t addressMode, uint32_t address, uint32_t dataMode, uint32_t dummy,
                    uint32_t length) {
    cmd->InstructionMode = instructionMode;
    cmd->Instruction = instruction;
    cmd->AddressMode = addressMode;
    cmd->AddressSize = QSPI_ADDRESS_24_BITS;
    cmd->Address = address;
    cmd->AlternateByteMode = QSPI_ALTERNATE_BYTES_NONE;
    cmd->DummyCycles = dummy;
    cmd->DataMode = dataMode;
    cmd->NbData = length;
    cmd->DdrMode = QSPI_DDR_MODE_DISABLE;
    cmd->DdrHoldHalfCycle = QSPI_DDR_HHC_ANALOG_DELAY;
    cmd->SIOOMode = QSPI_SIOO_INST_EVERY_CMD;
}

static bool ExecMode(uint8_t instruction, uint32_t instructionMode, uint8_t* pData, uint32_t length,
                     bool read) {
    QSPI_CommandTypeDef cmd = {0};

    FillCmd(&cmd, instruction, instructionMode, QSPI_ADDRESS_NONE, 0U,
            (length == 0U) ? QSPI_DATA_NONE : QSPI_DATA_1_LINE, 0U, length);

    if (!HalOk(HAL_QSPI_Command(&s_hqspi, &cmd, QSPI_TIMEOUT_CMD_MS))) {
        return false;
    }

    if (length == 0U) {
        return true;
    }

    if (read) {
        return HalOk(HAL_QSPI_Receive(&s_hqspi, pData, QSPI_TIMEOUT_CMD_MS));
    }

    return HalOk(HAL_QSPI_Transmit(&s_hqspi, pData, QSPI_TIMEOUT_CMD_MS));
}

static bool Exec(uint8_t instruction, uint8_t* pData, uint32_t length, bool read) {
    return ExecMode(instruction, QSPI_INSTRUCTION_1_LINE, pData, length, read);
}

static bool ResetChip(void) {
    if (!ExecMode(W25Q_CMD_ENABLE_RESET, QSPI_INSTRUCTION_1_LINE, NULL, 0U, false) ||
        !ExecMode(W25Q_CMD_RESET, QSPI_INSTRUCTION_1_LINE, NULL, 0U, false)) {
        return false;
    }
    if (!ExecMode(W25Q_CMD_ENABLE_RESET, QSPI_INSTRUCTION_4_LINES, NULL, 0U, false) ||
        !ExecMode(W25Q_CMD_RESET, QSPI_INSTRUCTION_4_LINES, NULL, 0U, false)) {
        return false;
    }

    HAL_Delay(QSPI_RESET_WAIT_MS);
    return true;
}

static bool WaitReady(void) {
    QSPI_CommandTypeDef cmd = {0};
    QSPI_AutoPollingTypeDef poll = {0};

    FillCmd(&cmd, W25Q_CMD_READ_STATUS1, QSPI_INSTRUCTION_1_LINE, QSPI_ADDRESS_NONE, 0U,
            QSPI_DATA_1_LINE, 0U, 1U);

    poll.Match = 0U;
    poll.Mask = W25Q_SR1_BUSY;
    poll.Interval = 0x10U;
    poll.StatusBytesSize = 1U;
    poll.MatchMode = QSPI_MATCH_MODE_AND;
    poll.AutomaticStop = QSPI_AUTOMATIC_STOP_ENABLE;

    return HalOk(HAL_QSPI_AutoPolling(&s_hqspi, &cmd, &poll, QSPI_TIMEOUT_CMD_MS));
}

static bool ReadJedec(QspiFlashId_t* pOut) {
    uint8_t raw[3] = {0};

    if (!Exec(W25Q_CMD_READ_JEDEC, raw, sizeof(raw), true)) {
        return false;
    }

    pOut->Manufacturer = raw[0];
    pOut->MemoryType = raw[1];
    pOut->Capacity = raw[2];
    return true;
}

static bool IdLooksLikeW25Q128(const QspiFlashId_t* pId) {
    return (pId->Manufacturer == W25Q_MFG_WINBOND) && (pId->Capacity == W25Q_CAP_128MBIT) &&
           ((pId->MemoryType == 0x40U) || (pId->MemoryType == 0x70U));
}

static bool EnableQuad(void) {
    uint8_t sr2 = 0U;

    if (!Exec(W25Q_CMD_READ_STATUS2, &sr2, 1U, true)) {
        return false;
    }
    if ((sr2 & W25Q_SR2_QE) != 0U) {
        return true;
    }

    sr2 |= W25Q_SR2_QE;
    if (!Exec(W25Q_CMD_WRITE_ENABLE, NULL, 0U, false)) {
        return false;
    }
    if (!Exec(W25Q_CMD_WRITE_STATUS2, &sr2, 1U, false)) {
        return false;
    }

    return WaitReady();
}

static void ConfigureMpu(bool enable) {
    MPU_Region_InitTypeDef mpu = {0};

    SCB_CleanInvalidateDCache();
    HAL_MPU_Disable();

    mpu.Enable = enable ? MPU_REGION_ENABLE : MPU_REGION_DISABLE;
    mpu.Number = MPU_REGION_NUMBER5;
    mpu.BaseAddress = QSPI_FLASH_BASE;
    mpu.Size = MPU_REGION_SIZE_16MB;
    mpu.SubRegionDisable = 0x0;
    mpu.TypeExtField = MPU_TEX_LEVEL0;
    mpu.AccessPermission = MPU_REGION_PRIV_RO;
    mpu.DisableExec = MPU_INSTRUCTION_ACCESS_ENABLE;
    mpu.IsShareable = MPU_ACCESS_NOT_SHAREABLE;
    mpu.IsCacheable = MPU_ACCESS_CACHEABLE;
    mpu.IsBufferable = MPU_ACCESS_NOT_BUFFERABLE;

    HAL_MPU_ConfigRegion(&mpu);
    HAL_MPU_Enable(MPU_PRIVILEGED_DEFAULT);
    __DSB();
    __ISB();
}

static bool EnterMapped(void) {
    QSPI_CommandTypeDef cmd = {0};
    QSPI_MemoryMappedTypeDef map = {0};

    FillCmd(&cmd, W25Q_CMD_FAST_READ_QUAD_IO, QSPI_INSTRUCTION_1_LINE, QSPI_ADDRESS_4_LINES, 0U,
            QSPI_DATA_4_LINES, 6U, 0U);

    map.TimeOutActivation = QSPI_TIMEOUT_COUNTER_DISABLE;
    map.TimeOutPeriod = 0U;

    if (!HalOk(HAL_QSPI_MemoryMapped(&s_hqspi, &cmd, &map))) {
        return false;
    }

    s_mapped = true;
    ConfigureMpu(true);
    return true;
}

static bool LeaveMapped(void) {
    if (!s_mapped) {
        return true;
    }

    ConfigureMpu(false);

    if (HAL_QSPI_Abort(&s_hqspi) != HAL_OK) {
        s_mapped = false;
        return false;
    }

    s_mapped = false;
    return true;
}

static QspiFlashStatus_t BringUp(void) {
    s_last_hal = 0U;
    NoteStep("clock");
    if (!ApplyClock(QSPI_PRESCALER_CONFIG, QSPI_SAMPLE_SHIFTING_NONE)) {
        return QSPI_FLASH_ERR_HAL;
    }

    NoteStep("reset");
    if (!ResetChip()) {
        return QSPI_FLASH_ERR_HAL;
    }

    NoteStep("jedec");
    if (!ReadJedec(&s_id)) {
        return QSPI_FLASH_ERR_HAL;
    }
    if (!IdLooksLikeW25Q128(&s_id)) {
        NoteStep("id");
        return QSPI_FLASH_ERR_ID;
    }

    NoteStep("quad");
    if (!EnableQuad()) {
        return QSPI_FLASH_ERR_READY;
    }

    NoteStep("map_clock");
    if (!ApplyClock(QSPI_PRESCALER_MAPPED, QSPI_SAMPLE_SHIFTING_HALFCYCLE)) {
        return QSPI_FLASH_ERR_HAL;
    }

    NoteStep("map");
    if (!EnterMapped()) {
        return QSPI_FLASH_ERR_MAP;
    }

    NoteStep("ok");
    return QSPI_FLASH_OK;
}

QspiFlashStatus_t QspiFlash_Init(void) {
    if (s_mapped) {
        return QSPI_FLASH_OK;
    }

    if (s_busy) {
        return QSPI_FLASH_ERR_BUSY;
    }
    s_busy = true;

    NoteStep("init");
    if (!s_ready) {
        s_hqspi.Instance = QUADSPI;
        s_hqspi.Init.ClockPrescaler = QSPI_PRESCALER_CONFIG;
        s_hqspi.Init.FifoThreshold = 4U;
        s_hqspi.Init.FlashSize = 23U; /* 16 МБ: 2^(23+1) */
        s_hqspi.Init.SampleShifting = QSPI_SAMPLE_SHIFTING_NONE;
        s_hqspi.Init.ChipSelectHighTime = QSPI_CS_HIGH_TIME_6_CYCLE;
        s_hqspi.Init.ClockMode = QSPI_CLOCK_MODE_0;
        s_hqspi.Init.FlashID = QSPI_FLASH_ID_1;
        s_hqspi.Init.DualFlash = QSPI_DUALFLASH_DISABLE;

        if (!HalOk(HAL_QSPI_Init(&s_hqspi))) {
            s_busy = false;
            return QSPI_FLASH_ERR_HAL;
        }

        s_ready = true;
    }

    const QspiFlashStatus_t status = BringUp();
    if (status != QSPI_FLASH_OK) {
        (void)LeaveMapped();
    }

    s_busy = false;
    return status;
}

bool QspiFlash_IsMapped(void) {
    return s_mapped;
}

void QspiFlash_GetId(QspiFlashId_t* pOut) {
    if (pOut != NULL) {
        *pOut = s_id;
    }
}

const char* QspiFlash_LastStepName(void) {
    return s_last_step;
}

uint32_t QspiFlash_LastHalError(void) {
    return s_last_hal;
}

QspiFlashStatus_t QspiFlash_Read(uint32_t addr, void* pDst, uint32_t len) {
    if ((pDst == NULL) || (len == 0U) || (addr >= QSPI_FLASH_SIZE) ||
        (len > (QSPI_FLASH_SIZE - addr))) {
        return QSPI_FLASH_ERR_PARAM;
    }
    if (s_busy) {
        return QSPI_FLASH_ERR_BUSY;
    }
    if (!s_mapped) {
        return QSPI_FLASH_ERR_MAP;
    }

    memcpy(pDst, (const void*)(QSPI_FLASH_BASE + addr), len);
    return QSPI_FLASH_OK;
}

const char* QspiFlash_StatusName(QspiFlashStatus_t status) {
    switch (status) {
        case QSPI_FLASH_OK:
            return "ok";
        case QSPI_FLASH_ERR_HAL:
            return "hal_error";
        case QSPI_FLASH_ERR_ID:
            return "unexpected_id";
        case QSPI_FLASH_ERR_READY:
            return "not_ready";
        case QSPI_FLASH_ERR_MAP:
            return "map_failed";
        case QSPI_FLASH_ERR_PARAM:
            return "bad_param";
        case QSPI_FLASH_ERR_BUSY:
            return "busy";
        default:
            return "unknown";
    }
}
