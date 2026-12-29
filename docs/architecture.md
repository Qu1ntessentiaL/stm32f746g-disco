# Устройство прошивки

Код разложен по слоям в `src/`, как в эталонном проекте new-shaver.
Зависимости направлены вниз и проверяются сборкой: модуль отдаёт наружу
только свой каталог заголовков.

| Слой | Каталог | Содержимое |
| --- | --- | --- |
| `app` | `src/app` | `main()`, задачи, исключения процессора |
| `shell` | `src/shell` | консоль на wsh-shell и команды |
| `ports` | `src/ports` | LVGL, FatFs, FreeRTOS |
| `drivers` | `src/drivers` | USART1 VCP через DMA |
| `periph` | `src/periph` | регистры GPIO для команд консоли |
| `bsp` | `src/bsp` | LCD, тачскрин, SDRAM, SD на STM32746G-DISCO |
| `platform` | `src/platform` | startup, тактирование, HAL MSP, timebase, newlib |

`logger` и `settings` — сквозные службы. Конфигурации HAL, FreeRTOS, LVGL,
FatFs и wsh-shell лежат в `third_party/config/`. Файл `cube/stm32f746g-disco.ioc`
оставлен как справочник по разводке; сгенерированный код CubeMX в сборке
не участвует.

На плате W25Q128JV, окно 16 МБ с `0x90000000`. `QspiFlash_Init()` открывает
окно до `lv_init()`: глифы `lv_font_*` и `ui_font_*` линкер кладёт в
`.extflash_rodata`. OpenOCD пишет эту секцию драйвером `stmqspi` той же
командой `program`, что и внутренний flash.
