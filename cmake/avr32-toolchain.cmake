# CMake toolchain file for the AVR32 UC3 cross-compiler (avr32-gcc 4.4.7).
#
# Bare-metal target: no OS, and we can't link a normal test executable during
# CMake's compiler probe (that needs the startup object + linker script), so we
# probe by building a static library instead.

set(CMAKE_SYSTEM_NAME Generic)
set(CMAKE_SYSTEM_PROCESSOR avr32)

set(CMAKE_C_COMPILER   avr32-gcc)
set(CMAKE_ASM_COMPILER avr32-gcc)

set(CMAKE_OBJCOPY avr32-objcopy CACHE FILEPATH "objcopy")
set(CMAKE_OBJDUMP avr32-objdump CACHE FILEPATH "objdump")
set(CMAKE_NM      avr32-nm      CACHE FILEPATH "nm")
set(CMAKE_SIZE    avr32-size    CACHE FILEPATH "size")

# Probe the compiler by building a static lib, not a full executable.
set(CMAKE_TRY_COMPILE_TARGET_TYPE STATIC_LIBRARY)

# Only look inside the sysroot for headers/libs; use host programs as-is.
set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)
