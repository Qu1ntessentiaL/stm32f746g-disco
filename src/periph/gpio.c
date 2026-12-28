#include "gpio.h"

static void GpioEnableClock(GPIO_TypeDef *port) {
    if (port == GPIOA) RCC->AHB1ENR |= RCC_AHB1ENR_GPIOAEN;
    else if (port == GPIOB) RCC->AHB1ENR |= RCC_AHB1ENR_GPIOBEN;
    else if (port == GPIOC) RCC->AHB1ENR |= RCC_AHB1ENR_GPIOCEN;
    else if (port == GPIOD) RCC->AHB1ENR |= RCC_AHB1ENR_GPIODEN;
    else if (port == GPIOE) RCC->AHB1ENR |= RCC_AHB1ENR_GPIOEEN;
    else if (port == GPIOF) RCC->AHB1ENR |= RCC_AHB1ENR_GPIOFEN;
    else if (port == GPIOG) RCC->AHB1ENR |= RCC_AHB1ENR_GPIOGEN;
    else if (port == GPIOH) RCC->AHB1ENR |= RCC_AHB1ENR_GPIOHEN;
    else if (port == GPIOI) RCC->AHB1ENR |= RCC_AHB1ENR_GPIOIEN;
#ifdef GPIOJ
    else if (port == GPIOJ) RCC->AHB1ENR |= RCC_AHB1ENR_GPIOJEN;
#endif
#ifdef GPIOK
    else if (port == GPIOK) RCC->AHB1ENR |= RCC_AHB1ENR_GPIOKEN;
#endif
    __DSB();
}

void GpioReg_Init(GPIO_TypeDef *port, uint8_t pin, GpioRegMode_t mode, GpioRegOutType_t type,
                  GpioRegPull_t pull, GpioRegSpeed_t speed) {
    const uint32_t pos = (uint32_t)pin * 2U;
    GpioEnableClock(port);
    port->MODER = (port->MODER & ~(0x3UL << pos)) | ((uint32_t)mode << pos);
    port->OTYPER = (port->OTYPER & ~(1UL << pin)) | ((uint32_t)type << pin);
    port->PUPDR = (port->PUPDR & ~(0x3UL << pos)) | ((uint32_t)pull << pos);
    port->OSPEEDR = (port->OSPEEDR & ~(0x3UL << pos)) | ((uint32_t)speed << pos);
}

void GpioReg_Set(GPIO_TypeDef *port, uint8_t pin) { port->BSRR = 1UL << pin; }
void GpioReg_Reset(GPIO_TypeDef *port, uint8_t pin) { port->BSRR = 1UL << (pin + 16U); }
void GpioReg_Toggle(GPIO_TypeDef *port, uint8_t pin) { port->ODR ^= 1UL << pin; }
bool GpioReg_Read(GPIO_TypeDef *port, uint8_t pin) { return (port->IDR & (1UL << pin)) != 0U; }
void GpioReg_Write(GPIO_TypeDef *port, uint8_t pin, bool state) {
    if (state) GpioReg_Set(port, pin); else GpioReg_Reset(port, pin);
}
