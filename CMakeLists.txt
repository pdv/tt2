cmake_minimum_required(VERSION 3.16...3.24)

# Use the AVR32 cross-toolchain (also settable via -DCMAKE_TOOLCHAIN_FILE=...).
if(NOT CMAKE_TOOLCHAIN_FILE)
    set(CMAKE_TOOLCHAIN_FILE ${CMAKE_SOURCE_DIR}/cmake/avr32-toolchain.cmake)
endif()

project(tt2 C ASM)

# Keep downloads outside build/ so clean builds work offline.
include(FetchContent)
file(STRINGS "${CMAKE_SOURCE_DIR}/cmake/avr32.sha256" LIB_ENTRY REGEX "  libavr32-")
separate_arguments(LIB_ENTRY UNIX_COMMAND "${LIB_ENTRY}")
list(GET LIB_ENTRY 0 LIB_SHA256)
list(GET LIB_ENTRY 1 LIB_ARCHIVE)
set(LIB_PATH "${CMAKE_SOURCE_DIR}/.deps/${LIB_ARCHIVE}")
if(NOT EXISTS "${LIB_PATH}" AND NOT FETCHCONTENT_SOURCE_DIR_LIBAVR32)
    message(FATAL_ERROR "Missing ${LIB_ARCHIVE}. Run make deps or restore .deps/ from backup.")
endif()
FetchContent_Declare(libavr32 URL "${LIB_PATH}" URL_HASH SHA256=${LIB_SHA256})
FetchContent_MakeAvailable(libavr32)

# Emit compile_commands.json so CLion (and clangd) get a full, always-in-sync
# code model with zero manual steps.
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# --- Target part ------------------------------------------------------------
set(PART uc3b0512)
set(ARCH ucr2)
set(ASF  ${libavr32_SOURCE_DIR}/asf)
set(CPU_FLAGS -march=${ARCH} -mpart=${PART})

# --- Include paths (config.mk INC_PATH, resolved against the ASF root) -------
set(INCLUDE_DIRS
    ${CMAKE_SOURCE_DIR}/module
    ${ASF}/avr32/drivers/usbb
    ${ASF}/common/services/usb
    ${ASF}/common/services/usb/uhc
    ${ASF}/common/services/usb/class/hid
    ${libavr32_SOURCE_DIR}/src
    ${libavr32_SOURCE_DIR}/conf
    ${libavr32_SOURCE_DIR}/conf/teletype
    ${ASF}/avr32/drivers/cpu/cycle_counter
    ${ASF}/avr32/drivers/flashc
    ${ASF}/avr32/drivers/gpio
    ${ASF}/avr32/drivers/intc
    ${ASF}/avr32/drivers/pm
    ${ASF}/avr32/drivers/spi
    ${ASF}/avr32/drivers/usart
    ${ASF}/avr32/utils
    ${ASF}/avr32/utils/debug
    ${ASF}/avr32/utils/preprocessor
    ${ASF}/common/boards
    ${ASF}/common/services/clock
    ${ASF}/common/services/delay
    ${ASF}/common/utils)

# --- Sources (config.mk CSRCS then ASSRCS — link order must be preserved) ---
set(SOURCES
    module/main.c
    module/engine.c
    module/keyboard.c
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

add_executable(tt2.elf ${SOURCES})
target_include_directories(tt2.elf PRIVATE ${INCLUDE_DIRS})
target_compile_definitions(tt2.elf PRIVATE BOARD=USER_BOARD UHD_ENABLE)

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
    COMMAND ${CMAKE_OBJCOPY} -O ihex   tt2.elf tt2.hex
    COMMAND ${CMAKE_OBJCOPY} -O binary tt2.elf tt2.bin
    COMMAND sh -c "${CMAKE_OBJDUMP} -h -S tt2.elf > tt2.lss"
    COMMAND sh -c "${CMAKE_NM} -n tt2.elf > tt2.sym"
    COMMAND ${CMAKE_SIZE} -Bx tt2.elf
    WORKING_DIRECTORY $<TARGET_FILE_DIR:tt2.elf>
    VERBATIM)
