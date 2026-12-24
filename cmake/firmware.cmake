enable_language(ASM)
include("${CMAKE_CURRENT_LIST_DIR}/board.cmake")
set(CPU_FLAGS -march=ucr2 -mpart=uc3b0512)

# Interface sources keep startup and interrupt objects in the original link order.
add_library(avr32_board INTERFACE)
target_sources(avr32_board INTERFACE
    ${ASF}/avr32/drivers/usbb/usbb_host.c
    ${ASF}/common/services/usb/uhc/uhc.c
    ${libavr32_SOURCE_DIR}/src/screen.c
    ${libavr32_SOURCE_DIR}/src/region.c
    ${libavr32_SOURCE_DIR}/src/font.c
    ${libavr32_SOURCE_DIR}/src/interrupts.c
    ${ASF}/avr32/drivers/flashc/flashc.c
    ${ASF}/avr32/drivers/gpio/gpio.c
    ${ASF}/avr32/drivers/intc/intc.c
    ${ASF}/avr32/drivers/spi/spi.c
    ${ASF}/avr32/drivers/usart/usart.c
    ${ASF}/avr32/utils/debug/print_funcs.c
    ${ASF}/common/services/clock/uc3b0_b1/sysclk.c
    ${ASF}/avr32/utils/startup/trampoline_uc3.S
    ${ASF}/avr32/drivers/intc/exception.S)

set(LINKER_SCRIPT ${libavr32_SOURCE_DIR}/src/link_uc3b0512.lds)

add_executable(tt2.elf module/main.c module/engine.c module/keyboard.c)
target_link_libraries(tt2.elf PRIVATE avr32_board)
target_include_directories(avr32_board INTERFACE ${INCLUDE_DIRS})
target_compile_definitions(avr32_board INTERFACE ${BOARD_DEFINITIONS})

# --- C compile flags (Makefile.avr32.in c_flags + config.mk CFLAGS) ---------
target_compile_options(tt2.elf PRIVATE
    $<$<COMPILE_LANGUAGE:C>:${CPU_FLAGS};-g3;-Os;-fshort-enums;-fno-common;-pipe;-Wall;-Wstrict-prototypes;-Wmissing-prototypes;-Werror-implicit-function-declaration;-Wpointer-arith;-mrelax;-mno-cond-exec-before-reload;-std=gnu99;-funsigned-char;-fno-strict-aliasing;-ffunction-sections;-fdata-sections>)

# --- ASM flags (Makefile.avr32.in a_flags: no -g/-Os/-std, adds cpp+__ASSEMBLY__)
set(ASM_INC_FLAGS "")
foreach(dir ${INCLUDE_DIRS})
    list(APPEND ASM_INC_FLAGS -I${dir} -Wa,-I${dir})
endforeach()
target_compile_options(tt2.elf PRIVATE
    $<$<COMPILE_LANGUAGE:ASM>:${CPU_FLAGS};-pipe;${ASM_INC_FLAGS};-mrelax;-x;assembler-with-cpp;-D__ASSEMBLY__>)

# --- Link flags (Makefile.avr32.in l_flags + config.mk LDFLAGS) -------------
target_link_options(tt2.elf PRIVATE
    ${CPU_FLAGS}
    -Os
    -Wl,-e,_trampoline,--defsym=__flash_nvram_size__=200K
    -pipe
    -Wl,--relax,--direct-data
    -Wl,--gc-sections
    -Wl,-T,${LINKER_SCRIPT}
    -Wl,-Map=tt2.map,--cref)
set_target_properties(tt2.elf PROPERTIES LINK_DEPENDS ${LINKER_SCRIPT})

# --- Post-build: same artifacts the ASF makefile produces -------------------
add_custom_command(TARGET tt2.elf POST_BUILD
    BYPRODUCTS tt2.hex tt2.bin tt2.lss tt2.sym tt2.map
    COMMAND ${CMAKE_OBJCOPY} -O ihex   tt2.elf tt2.hex
    COMMAND ${CMAKE_OBJCOPY} -O binary tt2.elf tt2.bin
    COMMAND sh -c "${CMAKE_OBJDUMP} -h -S tt2.elf > tt2.lss"
    COMMAND sh -c "${CMAKE_NM} -n tt2.elf > tt2.sym"
    COMMAND ${CMAKE_SIZE} -Bx tt2.elf
    WORKING_DIRECTORY $<TARGET_FILE_DIR:tt2.elf>
    VERBATIM)
