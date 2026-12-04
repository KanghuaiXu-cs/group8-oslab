cmake_minimum_required(VERSION 3.17)
project(lab5 NONE)

# Keep Make's RV64 cross-compile, linker scripts, and embedded user ELFs.
find_program(LAB5_MAKE NAMES gmake make)
if(NOT LAB5_MAKE)
    message(FATAL_ERROR "Lab 5 needs GNU Make and the RISC-V cross toolchain.")
endif()

file(GLOB_RECURSE LAB5_SOURCES CONFIGURE_DEPENDS
    "kern/*.c" "kern/*.h" "kern/*.S"
    "libs/*.c" "libs/*.h"
    "user/*.c" "user/*.h" "user/*.S"
    "tools/*.ld")
add_custom_target(lab5 ALL
    COMMAND "${LAB5_MAKE}"
    WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
    SOURCES ${LAB5_SOURCES} Makefile
    USES_TERMINAL
    VERBATIM)
