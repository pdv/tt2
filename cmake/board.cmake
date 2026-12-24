# Use the same pinned board headers for AVR32 builds and native editing.
include(FetchContent)
set(MANIFEST "${CMAKE_CURRENT_LIST_DIR}/avr32.sha256")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${MANIFEST}")
function(pinned_archive prefix name)
    file(STRINGS "${MANIFEST}" entry REGEX "  ${name}-")
    separate_arguments(entry UNIX_COMMAND "${entry}")
    list(GET entry 0 hash)
    list(GET entry 1 archive)
    set(${prefix}_SHA256 "${hash}" PARENT_SCOPE)
    set(${prefix}_PATH "${PROJECT_SOURCE_DIR}/.deps/${archive}" PARENT_SCOPE)
endfunction()

pinned_archive(LIB libavr32)
if(NOT EXISTS "${LIB_PATH}" AND NOT FETCHCONTENT_SOURCE_DIR_LIBAVR32)
    if(CMAKE_SYSTEM_PROCESSOR STREQUAL "avr32")
        message(FATAL_ERROR "Missing ${LIB_PATH}. Run ./deps.sh libavr32 first.")
    endif()
    message(STATUS "Run ./deps.sh editor and reconfigure for board header completion")
    return()
endif()
FetchContent_Declare(libavr32 URL "${LIB_PATH}" URL_HASH SHA256=${LIB_SHA256})
FetchContent_MakeAvailable(libavr32)

set(ASF ${libavr32_SOURCE_DIR}/asf)
set(BOARD_DEFINITIONS BOARD=USER_BOARD UHD_ENABLE)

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

if(CMAKE_SYSTEM_PROCESSOR STREQUAL "avr32")
    return()
endif()

# The device ZIP contains an avr32/ directory which must stay intact.
pinned_archive(HEADER avr32-headers)
if(NOT EXISTS "${HEADER_PATH}")
    message(STATUS "Run ./deps.sh editor and reconfigure for board header completion")
    return()
endif()
set(DEVICE_INCLUDE "${PROJECT_BINARY_DIR}/board/${HEADER_SHA256}")
if(NOT EXISTS "${DEVICE_INCLUDE}/avr32/uc3b0512.h")
    file(SHA256 "${HEADER_PATH}" ACTUAL_SHA256)
    if(NOT ACTUAL_SHA256 STREQUAL HEADER_SHA256)
        message(FATAL_ERROR "Checksum mismatch for ${HEADER_PATH}")
    endif()
    file(ARCHIVE_EXTRACT INPUT "${HEADER_PATH}" DESTINATION "${DEVICE_INCLUDE}")
endif()

# Only clangd reads these flags. Never pass host flags to the firmware compiler.
set(FLAGS -std=gnu99 -fshort-enums -funsigned-char
    -D__AVR32__ -D__AVR32_UC3B0512__
    -include "${CMAKE_CURRENT_LIST_DIR}/clangd-avr32.h")
foreach(def IN LISTS BOARD_DEFINITIONS)
    list(APPEND FLAGS "-D${def}")
endforeach()
foreach(dir IN LISTS INCLUDE_DIRS DEVICE_INCLUDE)
    list(APPEND FLAGS "-I${dir}")
endforeach()
list(JOIN FLAGS "\n" BOARD_FLAGS)
file(GENERATE OUTPUT "${PROJECT_BINARY_DIR}/board/compile_flags.txt" CONTENT "${BOARD_FLAGS}\n")
