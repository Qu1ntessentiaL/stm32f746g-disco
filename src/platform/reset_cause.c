#include "reset_cause.h"

#include "stm32f7xx_hal.h"

static uint32_t s_csr;

void ResetCause_Latch(void) {
    s_csr = RCC->CSR;
    __HAL_RCC_CLEAR_RESET_FLAGS();
}

const char *ResetCause_Describe(void) {
    if (s_csr & RCC_CSR_IWDGRSTF) return "iwdg";
    if (s_csr & RCC_CSR_WWDGRSTF) return "wwdg";
    if (s_csr & RCC_CSR_SFTRSTF) return "software";
    if (s_csr & RCC_CSR_PORRSTF) return "power-on";
    if (s_csr & RCC_CSR_PINRSTF) return "pin";
    if (s_csr & RCC_CSR_BORRSTF) return "bor";
    if (s_csr & RCC_CSR_LPWRRSTF) return "low-power";
    return "unknown";
}
