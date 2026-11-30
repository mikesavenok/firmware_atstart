cmake_minimum_required(VERSION 3.22)

#
# User is free to modify the file as much as necessary
#

# Setup compiler settings
set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS ON)


# Define the build type
if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE "Debug")
endif()

# Set the project name
set(CMAKE_PROJECT_NAME AT32F437ZMT7_WorkBench)

# Include toolchain file
include("cmake/gcc-arm-none-eabi.cmake")

# Enable compile command to ease indexing with e.g. clangd
set(CMAKE_EXPORT_COMPILE_COMMANDS TRUE)

# Core project settings
project(${CMAKE_PROJECT_NAME})
message("Build type: " ${CMAKE_BUILD_TYPE})

# Enable CMake support for ASM and C languages
enable_language(C ASM)

# Create an executable object type
add_executable(${CMAKE_PROJECT_NAME})

# Add at32_workbench generated sources
add_subdirectory(cmake/at32_workbench)

# Link directories setup
target_link_directories(${CMAKE_PROJECT_NAME} PRIVATE
    # Add user defined library search paths
)

# Add sources to executable
target_sources(${CMAKE_PROJECT_NAME} PRIVATE
    project/user/analog/analog_control.c
    project/user/discrete/discrete_control.c
    project/user/port/com_port.c
    project/user/modbus/modbus_table.c
    project/user/modbus/modbus_rtu_slave.c
    project/user/modbus/modbus_rtu_master.c
    project/user/modbus/modbus_tcp_slave.c
    project/user/iobus/io_bus.c
    project/user/iobus/io_board.c
    project/user/algorithm/retain.c
    project/user/algorithm/library/standard/timer.c
    project/user/algorithm/program/prg_plc.c
    project/user/algorithm/program/prg_ventilation.c
    project/user/algorithm/program/prg_modbus.c
    project/user/algorithm/program/prg_modbus_desc.c
    project/user/algorithm/app.c
    project/user/algorithm/library/standard/trigger.c
    project/user/algorithm/fb/damper.c
    # Add user sources here
)

# Add include paths
target_include_directories(${CMAKE_PROJECT_NAME} PRIVATE
    project/user
    #project/user/discrete
    # Add user defined include paths
)

# Add project symbols (macros)
target_compile_definitions(${CMAKE_PROJECT_NAME} PRIVATE
    # Add user defined symbols
)

# Карта регистров (prg_modbus.h) держит сегменты таблицы как «окно» на массивы
# байт (ADR + SIZEOF по-кодесисовски) и копирует их через memcpy. Strict aliasing
# здесь не нужен, но флаг оставлен без изменений: он страхует любые будущие
# приведения указателей в модулях Modbus
target_compile_options(${CMAKE_PROJECT_NAME} PRIVATE -fno-strict-aliasing)

# Add linked libraries
target_link_libraries(${CMAKE_PROJECT_NAME}
    at32_workbench

    # Add user defined libraries
)

# -----------------------------------------------------------------------------
# doc/registers.csv — карта регистров Modbus из X-списков prg_modbus.h.
# Скрипт cmake/gen_registers.cmake (чистый CMake, без Python) пишет сухой CSV
# (UTF-8 с BOM, разделитель «;» — открывается в Excel). Правило перезапускается,
# когда изменился список переменных, размеры сегментов или сам скрипт.
# -----------------------------------------------------------------------------
set(REGISTERS_CSV ${CMAKE_CURRENT_SOURCE_DIR}/doc/registers.csv)

add_custom_command(
    OUTPUT ${REGISTERS_CSV}
    COMMAND ${CMAKE_COMMAND}
        "-DMODBUS_MAP_H=${CMAKE_CURRENT_SOURCE_DIR}/project/user/algorithm/program/prg_modbus.h"
        "-DMODBUS_TABLE_H=${CMAKE_CURRENT_SOURCE_DIR}/project/user/modbus/modbus_table.h"
        "-DMODBUS_MAP_C=${CMAKE_CURRENT_SOURCE_DIR}/project/user/algorithm/program/prg_modbus.c"
        "-DREGISTERS_CSV=${REGISTERS_CSV}"
        -P "${CMAKE_CURRENT_SOURCE_DIR}/cmake/gen_registers.cmake"
    DEPENDS
        cmake/gen_registers.cmake
        project/user/algorithm/program/prg_modbus.h
        project/user/modbus/modbus_table.h
        project/user/algorithm/program/prg_modbus.c
    COMMENT "Карта регистров -> doc/registers.csv"
    VERBATIM
)

add_custom_target(registers_csv ALL DEPENDS ${REGISTERS_CSV})
add_dependencies(${CMAKE_PROJECT_NAME} registers_csv)
