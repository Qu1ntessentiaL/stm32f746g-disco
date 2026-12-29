# Post-Build Commands for STM32 Firmware
#
# После каждой линковки остаются только дешёвые артефакты: HEX, BIN и таблица
# размеров. Дизассемблер с исходниками и отчёты nm - отдельные цели: objdump -S
# по Debug-образу с -g3 занимает больше времени, чем сама компиляция правки.

# Find required utilities
find_program(OBJCOPY arm-none-eabi-objcopy REQUIRED)
find_program(SIZE arm-none-eabi-size REQUIRED)
find_program(OBJDUMP arm-none-eabi-objdump REQUIRED)
find_program(NM arm-none-eabi-nm REQUIRED)

function(add_firmware_post_build_commands TARGET_NAME)
    set(SECTIONS_FILE "${CMAKE_BINARY_DIR}/${TARGET_NAME}_sections.txt")

    add_custom_command(TARGET ${TARGET_NAME} POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E echo "Generating HEX and BIN files..."

        COMMAND ${OBJCOPY} -O ihex
            $<TARGET_FILE:${TARGET_NAME}>
            $<TARGET_FILE_BASE_NAME:${TARGET_NAME}>.hex

        COMMAND ${OBJCOPY} -O binary
            --remove-section=.extflash_text
            --remove-section=.extflash_rodata
            $<TARGET_FILE:${TARGET_NAME}>
            $<TARGET_FILE_BASE_NAME:${TARGET_NAME}>.bin

        COMMAND ${SIZE} -A -x $<TARGET_FILE:${TARGET_NAME}> > ${SECTIONS_FILE}

        COMMENT "Post-build: Generating HEX, BIN and section report"
        VERBATIM
    )
endfunction()

function(add_disasm_target TARGET_NAME)
    set(OUT_FILE "${CMAKE_BINARY_DIR}/${TARGET_NAME}_disasm.s")

    add_custom_target(disasm
        COMMAND ${OBJDUMP} -d -S -M force-thumb -M reg-names-std
            $<TARGET_FILE:${TARGET_NAME}>
            > ${OUT_FILE}
        DEPENDS ${TARGET_NAME}
        BYPRODUCTS ${OUT_FILE}
        COMMENT "Disassembly with source: ${OUT_FILE}"
        VERBATIM
    )
endfunction()

function(add_symbol_sizes_target TARGET_NAME)
    set(OUT_FILE "${CMAKE_BINARY_DIR}/symbol_sizes.txt")
    set(TMP_ELF "${CMAKE_BINARY_DIR}/_nm_sizes.elf")

    add_custom_target(symbol_sizes
        COMMAND ${CMAKE_COMMAND} -E echo "=================================================" > ${OUT_FILE}
        COMMAND ${CMAKE_COMMAND} -E echo "SYMBOL SIZE REPORT" >> ${OUT_FILE}
        COMMAND ${CMAKE_COMMAND} -E echo "Target: ${TARGET_NAME}" >> ${OUT_FILE}
        COMMAND ${CMAKE_COMMAND} -E echo "=================================================" >> ${OUT_FILE}
        COMMAND ${OBJCOPY} -R .comment $<TARGET_FILE:${TARGET_NAME}> ${TMP_ELF}
        COMMAND ${NM} -S --size-sort -r ${TMP_ELF} >> ${OUT_FILE}
        COMMAND ${CMAKE_COMMAND} -E rm -f ${TMP_ELF}
        DEPENDS ${TARGET_NAME}
        BYPRODUCTS ${OUT_FILE}
        COMMENT "Symbol sizes: ${OUT_FILE}"
        VERBATIM
    )
endfunction()

function(add_symbol_addresses_target TARGET_NAME)
    set(OUT_FILE "${CMAKE_BINARY_DIR}/symbol_addresses.txt")
    set(TMP_ELF "${CMAKE_BINARY_DIR}/_nm_addresses.elf")

    add_custom_target(symbol_addresses
        COMMAND ${CMAKE_COMMAND} -E echo "=================================================" > ${OUT_FILE}
        COMMAND ${CMAKE_COMMAND} -E echo "SYMBOL ADDRESS REPORT" >> ${OUT_FILE}
        COMMAND ${CMAKE_COMMAND} -E echo "Target: ${TARGET_NAME}" >> ${OUT_FILE}
        COMMAND ${CMAKE_COMMAND} -E echo "=================================================" >> ${OUT_FILE}
        COMMAND ${OBJCOPY} -R .comment $<TARGET_FILE:${TARGET_NAME}> ${TMP_ELF}
        COMMAND ${NM} -S -n ${TMP_ELF} >> ${OUT_FILE}
        COMMAND ${CMAKE_COMMAND} -E rm -f ${TMP_ELF}
        DEPENDS ${TARGET_NAME}
        BYPRODUCTS ${OUT_FILE}
        COMMENT "Symbol addresses: ${OUT_FILE}"
        VERBATIM
    )
endfunction()

function(add_text_info_target TARGET_NAME)
    if (WIN32)
        set(GREP_CMD findstr)
    else ()
        set(GREP_CMD grep)
    endif ()

    add_custom_target(text_info
        COMMAND ${CMAKE_COMMAND} -E echo ".text Section"
        COMMAND arm-none-eabi-objdump -t $<TARGET_FILE:${TARGET_NAME}> | ${GREP_CMD} ".text"
        DEPENDS ${TARGET_NAME}
        COMMENT "Analyzing .text section"
        VERBATIM
    )
endfunction()

function(add_erase_flash_target)
    add_custom_target(erase_flash
        COMMAND ${CMAKE_COMMAND} -E echo "Erasing flash memory..."
        COMMAND openocd
            -f stm32f746g-disco.cfg
            -c "reset_config none; init; reset run; halt; stm32f7x mass_erase 0; shutdown"
        WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}
        COMMENT "Erasing flash memory of STM32F746"
        VERBATIM
    )
endfunction()

function(add_flash_target TARGET_NAME)
    add_custom_target(flash
        COMMAND ${CMAKE_COMMAND} -E echo "Flashing firmware..."
        COMMAND openocd
            -f stm32f746g-disco.cfg
            -c "program $<TARGET_FILE:${TARGET_NAME}> verify reset exit"
        DEPENDS ${TARGET_NAME}
        WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}
        COMMENT "Flashing firmware to STM32F746 (internal flash and QSPI)"
        VERBATIM
    )
endfunction()
