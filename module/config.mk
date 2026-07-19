# tt2 - minimal teletype "hello world"
#
# Stripped-down ASF build config. Compiles only what is needed to boot the
# UC3B0512, bring up the clocks/SPI, and draw text to the OLED.
#
# Original teletype config.mk (c) Atmel Corporation, BSD-style ASF license.

# project name
THIS = tt2

# Path to top level ASF directory relative to this project directory.
PRJ_PATH = ../libavr32/asf

# Target CPU architecture: ap, ucr1, ucr2 or ucr3
ARCH = ucr2

# Target part
PART = uc3b0512

# Target device flash memory details ([cfi|internal]@address)
FLASH = internal@0x80000000

# Clock source to use when programming; xtal, extclk or int
PROG_CLOCK = int

# Application target name.
TARGET = $(THIS).elf

# List of C source files.
#
# This is the whole point of the project: instead of the ~90 files the full
# teletype firmware compiles, we build only the boot + screen path.
CSRCS = \
	../module/main.c					\
	../libavr32/src/screen.c				\
	../libavr32/src/region.c				\
	../libavr32/src/font.c					\
	../libavr32/src/interrupts.c				\
	avr32/drivers/flashc/flashc.c				\
	avr32/drivers/gpio/gpio.c				\
	avr32/drivers/intc/intc.c				\
	avr32/drivers/pm/pm.c					\
	avr32/drivers/pm/pm_conf_clocks.c			\
	avr32/drivers/pm/power_clocks_lib.c			\
	avr32/drivers/spi/spi.c					\
	avr32/drivers/usart/usart.c				\
	avr32/utils/debug/print_funcs.c				\
	common/services/clock/uc3b0_b1/sysclk.c

# List of assembler source files.
ASSRCS = \
	avr32/utils/startup/trampoline_uc3.S			\
	avr32/drivers/intc/exception.S

# List of include paths.
INC_PATH = \
	../src							\
	../conf							\
	../conf/teletype					\
	avr32/boards						\
	avr32/drivers/cpu/cycle_counter				\
	avr32/drivers/flashc					\
	avr32/drivers/gpio					\
	avr32/drivers/intc					\
	avr32/drivers/pm					\
	avr32/drivers/spi					\
	avr32/drivers/usart					\
	avr32/utils						\
	avr32/utils/debug					\
	avr32/utils/preprocessor				\
	common/boards						\
	common/services/clock					\
	common/services/delay					\
	common/utils

# Additional search paths for libraries.
LIB_PATH =

# List of libraries to use during linking.
LIBS =

# Path relative to top level directory pointing to a linker script.
LINKER_SCRIPT = ../src/link_uc3b0512.lds

# Additional options for debugging.
DBGFLAGS =

# Application optimization used during compilation and linking:
OPTIMIZATION = -Os

# Extra flags to use when archiving.
ARFLAGS =

# Extra flags to use when assembling.
ASFLAGS =

# Extra flags to use when compiling.
CFLAGS = -fshort-enums -fno-common

# Preprocessor symbol definitions
CPPFLAGS = -D BOARD=USER_BOARD

# Extra flags to use when linking
LDFLAGS = -Wl,-e,_trampoline,--defsym=__flash_nvram_size__=200K

# Pre- and post-build commands
PREBUILD_CMD =
POSTBUILD_CMD =
