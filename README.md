# stm32f746g-disco

Прошивка для STM32F746G-DISCO. Устройство слоёв описано в
[docs/architecture.md](docs/architecture.md).

## Сборка

```bash
git submodule update --init --recursive
cmake --preset Debug
cmake --build build/Debug
```

Цель `flash` пишет и внутренний flash, и внешний QSPI: там лежат шрифты LVGL.

## Консоль

USART1 VCP, 115200 8N1. Вход: `admin` / `1234` или `user` / `qwer`.
В Debug вход выполняется сам.

`help` перечисляет команды.
