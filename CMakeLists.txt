cmake_minimum_required(VERSION 3.21...3.31)
project(tt2 LANGUAGES C)

if(CMAKE_SYSTEM_PROCESSOR STREQUAL "avr32")
    include(cmake/firmware.cmake)
    return()
endif()

set(CMAKE_C_STANDARD 99)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)
add_compile_options(-Wall -Wextra -Werror)

option(TT2_SANITIZE "Run the native tests with ASan and UBSan" OFF)
if(TT2_SANITIZE)
    add_compile_options(-fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer)
    add_link_options(-fsanitize=address,undefined)
endif()

add_library(engine STATIC module/engine.c)
target_include_directories(engine PUBLIC module)

enable_testing()
add_executable(test-engine tests/engine.c)
target_compile_options(test-engine PRIVATE -UNDEBUG)
target_link_libraries(test-engine PRIVATE engine)
add_test(NAME engine COMMAND test-engine)

add_executable(tt2-sim simulator/main.c)
target_link_libraries(tt2-sim PRIVATE engine)
add_custom_target(sim COMMAND tt2-sim USES_TERMINAL)
add_test(NAME simulator COMMAND ${CMAKE_COMMAND}
    "-DSIM=$<TARGET_FILE:tt2-sim>" -P "${PROJECT_SOURCE_DIR}/tests/simulator.cmake")

if(NOT TT2_SANITIZE)
    include(cmake/board.cmake)
endif()
