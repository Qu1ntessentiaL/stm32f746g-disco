/*
******************************************************************************
**

**  File        : LinkerScript.ld
**
**  Author		: STM32CubeMX
**
**  Abstract    : Linker script for STM32F746NGHx series
**                1024Kbytes FLASH and 320Kbytes RAM
**
**                Set heap size, stack size and stack location according
**                to application requirements.
**
**                Set memory bank area and size if external memory is used.
**
**  Target      : STMicroelectronics STM32
**
**  Distribution: The file is distributed “as is,” without any warranty
**                of any kind.
**
*****************************************************************************
** @attention
**
** <h2><center>&copy; COPYRIGHT(c) 2019 STMicroelectronics</center></h2>
**
** Redistribution and use in source and binary forms, with or without modification,
** are permitted provided that the following conditions are met:
**   1. Redistributions of source code must retain the above copyright notice,
**      this list of conditions and the following disclaimer.
**   2. Redistributions in binary form must reproduce the above copyright notice,
**      this list of conditions and the following disclaimer in the documentation
**      and/or other materials provided with the distribution.
**   3. Neither the name of STMicroelectronics nor the names of its contributors
**      may be used to endorse or promote products derived from this software
**      without specific prior written permission.
**
** THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS "AS IS"
** AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE
** IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE
** DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT HOLDER OR CONTRIBUTORS BE LIABLE
** FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL
** DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR
** SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER
** CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY,
** OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE
** OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
**
*****************************************************************************
*/

/* Entry Point */
ENTRY(Reset_Handler)

/* Highest address of the user mode stack */
_estack = ORIGIN(SRAM1) + LENGTH(SRAM1);    /* end of RAM */
/* Generate a link error if heap and stack don't fit into RAM */
_Min_Heap_Size = 0x4000;      /* required amount of heap  */
_Min_Stack_Size = 0x2000; /* required amount of stack */

/* Specify the memory areas */
/* See RM0385 Page 70 */
MEMORY
{
    /* Internal instruction TCM RAM (for critical real-time routines) (accessible only by CPU)
       ITCMRAM(16KB)  : 0x00000000 - 0x00003FFF */
    ITCMRAM (xrw)  : ORIGIN = 0x00000000, LENGTH = 16K
    /* Internal SRAM: DTCM (64KB) + SRAM1(240KB) + SRAM2(16KB)
       DTCM (64KB)  : 0x20000000 - 0x2000FFFF
       SRAM1(240KB) : 0x20010000 - 0x2004BFFF
       SRAM2(16KB)  : 0x2004C000 - 0x2004FFFF */
    /* RAM (xrw)      : ORIGIN = 0x20000000, LENGTH = 320K */
    DTCMRAM (xrw)  : ORIGIN = 0x20000000, LENGTH = 64K
    SRAM1 (xrw)    : ORIGIN = 0x20010000, LENGTH = 240K
    SRAM2 (xrw)    : ORIGIN = 0x2004C000, LENGTH = 16K
    /* Internal Flash
       0x08000000 - 0x080FFFFF */
    FLASH (rx)      : ORIGIN = 0x08000000, LENGTH = 1024K
    /* External QSPIFLASH W25Q128JV: 16Mb
       0x90000000 - 0x91000000 */
    QSPIFLASH (rx)  : ORIGIN = 0x90000000, LENGTH = 16M             /* External QSPI Flash */
    /* External SDRAM IS42S32400F-6BL: 1Mb x 32 x 4 Banks (used DQ[15..0])
       0xD0000000 - 0xD07FFFFF */
    SDRAM_DATA (xrw): ORIGIN = 0xC0000000, LENGTH = 8M - 0x1FE000  /* External SDRAM */
    SDRAM_LVGL (xrw): ORIGIN = 0xC0602000, LENGTH = 0x1FE000       /* External SDRAM */
}

/* Define output sections */
SECTIONS
{
  /* The startup code goes first into FLASH */
  .isr_vector :
  {
    . = ALIGN(4);
    KEEP(*(.isr_vector)) /* Startup code */
    . = ALIGN(4);
  } >FLASH

  /* Код, критичный ко времени выполнения: хранится во FLASH, на старте
     копируется в ITCM. 16 КБ, поэтому сюда входят только горячие файлы
     программного рендера RGB565. Объявлен до .text: иначе .text забрал бы
     эти объекты первым. */
  _sifast_code = LOADADDR(.fast_code);

  .fast_code :
  {
    . = ALIGN(4);
    _sfast_code = .;
    *(.fast_code)
    *(.fast_code*)
    *liblvgl.a:lv_draw_sw_blend.c.obj(.text .text.*)
    *liblvgl.a:lv_draw_sw_blend_to_rgb565.c.obj(.text .text.*)
    *liblvgl.a:lv_draw_sw_fill.c.obj(.text .text.*)
    *liblvgl.a:lv_draw_sw_letter.c.obj(.text .text.*)
    *liblvgl.a:lv_draw_label.c.obj(.text .text.*)
    . = ALIGN(4);
    _efast_code = .;
  } >ITCMRAM AT> FLASH

  /* The program code and other data goes into FLASH */
  .text :
  {
    . = ALIGN(4);
    *(.text)           /* .text sections (code) */
    *(.text*)          /* .text* sections (code) */
    *(.glue_7)         /* glue arm to thumb code */
    *(.glue_7t)        /* glue thumb to arm code */
    *(.eh_frame)

    KEEP (*(.init))
    KEEP (*(.fini))

    . = ALIGN(4);
    _etext = .;        /* define a global symbols at end of code */
  } >FLASH

  /* Constant data goes into FLASH. Глифы lv_font_*.c и ui_font_*.c
     исключены: их .rodata.* забирает .extflash_rodata. Движок fmt_txt
     шрифтом не является и остаётся здесь. */
  .rodata :
  {
    . = ALIGN(4);
    *(EXCLUDE_FILE (*lv_font_* *ui_font_*) .rodata)
    *(EXCLUDE_FILE (*lv_font_* *ui_font_*) .rodata*)
    *lv_font_fmt_txt*(.rodata .rodata*)
    *lv_font_manager*(.rodata .rodata*)
    . = ALIGN(4);
  } >FLASH

  .shell_commands :
  {
    . = ALIGN(4);
    _sshell_commands = .;
    KEEP(*(.shell_commands))
    _eshell_commands = .;
  } >FLASH

  .settings :
  {
    . = ALIGN(4);
    _ssettings = .;
    KEEP(*(.settings))
    _esettings = .;
  } >FLASH

  .fw_info :
  {
    . = ALIGN(4);
    KEEP(*(.fw_info))
    . = ALIGN(4);
  } >FLASH

  .ARM.extab   : { *(.ARM.extab* .gnu.linkonce.armextab.*) } >FLASH
  .ARM : {
    __exidx_start = .;
    *(.ARM.exidx*)
    __exidx_end = .;
  } >FLASH

  .preinit_array     :
  {
    PROVIDE_HIDDEN (__preinit_array_start = .);
    KEEP (*(.preinit_array*))
    PROVIDE_HIDDEN (__preinit_array_end = .);
  } >FLASH
  .init_array :
  {
    PROVIDE_HIDDEN (__init_array_start = .);
    KEEP (*(SORT(.init_array.*)))
    KEEP (*(.init_array*))
    PROVIDE_HIDDEN (__init_array_end = .);
  } >FLASH
  .fini_array :
  {
    PROVIDE_HIDDEN (__fini_array_start = .);
    KEEP (*(SORT(.fini_array.*)))
    KEEP (*(.fini_array*))
    PROVIDE_HIDDEN (__fini_array_end = .);
  } >FLASH

  /* used by the startup to initialize data */
  _sidata = LOADADDR(.data);

  /* Initialized data sections goes into RAM, load LMA copy after code */
  .data : 
  {
    . = ALIGN(4);
    _sdata = .;        /* create a global symbol at data start */
    *(.data)           /* .data sections */
    *(.data*)          /* .data* sections */

    . = ALIGN(4);
    _edata = .;        /* define a global symbol at data end */
  } >SRAM1 AT> FLASH

  
  /* Uninitialized data section */
  . = ALIGN(4);
  .bss :
  {
    /* This is used by the startup in order to initialize the .bss secion */
    _sbss = .;         /* define a global symbol at bss start */
    __bss_start__ = _sbss;
    *(.bss)
    *(.bss*)
    *(COMMON)

    . = ALIGN(4);
    _ebss = .;         /* define a global symbol at bss end */
    __bss_end__ = _ebss;
  } >SRAM1

  /* User_heap_stack section, used to check that there is enough RAM left */
  ._user_heap_stack :
  {
    . = ALIGN(8);
    PROVIDE ( end = . );
    PROVIDE ( _end = . );
    . = . + _Min_Heap_Size;
    . = . + _Min_Stack_Size;
    . = ALIGN(8);
  } >SRAM1

  /* External QSPI Flash: код и константы читаются из окна 0x90000000
     после memory-mapped. Макросы - в mem_sections.h. */
  .extflash_text :
  {
    . = ALIGN(4);
    KEEP(*(.extflash_text))
    KEEP(*(.extflash_text*))
    . = ALIGN(4);
  } >QSPIFLASH

  .extflash_rodata :
  {
    . = ALIGN(4);
    KEEP(*(.extflash_rodata))
    KEEP(*(.extflash_rodata*))
    /* Глифы, кернинг и описатель. Читать можно только после QspiFlash_Init(). */
    *lv_font_*(.rodata .rodata*)
    *ui_font_*(.rodata .rodata*)
    . = ALIGN(4);
  } >QSPIFLASH

  /* External SDRAM section for data */
  .sdram_data (NOLOAD) :
  {
    . = ALIGN(4);
    _ssdram = .;
    *(.sdram_data)
    *(.sdram_data*)
    . = ALIGN(4);
    _esdram = .;
  } >SDRAM_DATA

  .dma_buffers (NOLOAD) :
  {
    . = ALIGN(32);
    *(.dma_buffers)
    *(.dma_buffers*)
    . = ALIGN(32);
  } >SRAM1

  .shell_history (NOLOAD) :
  {
    KEEP(*(.SHELL_HISTORY_DATA))
  } >SRAM1

  /* External SDRAM section for lvgl_buffer1 and lvgl_buffer2 */
  .sdram_lvgl (NOLOAD) :
  {
    KEEP(*(.lvgl_buffer))
  } >SDRAM_LVGL

  /* DTCM: стеки задач и куча LVGL. DMA сюда не ходит, D-Cache тоже. */
  .dtcm_bss (NOLOAD) :
  {
    . = ALIGN(4);
    _sdtcm_bss = .;
    *(.dtcm_bss)
    *(.dtcm_bss*)
    . = ALIGN(4);
    _edtcm_bss = .;
  } >DTCMRAM

  /* Remove information from the standard libraries */
  /DISCARD/ :
  {
    libc.a ( * )
    libm.a ( * )
    libgcc.a ( * )
  }

}


