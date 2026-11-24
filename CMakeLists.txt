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
    project/user/modbus/modbus_map.c
    project/user/modbus/modbus_rtu_slave.c
    project/user/modbus/modbus_rtu_master.c
    project/user/modbus/modbus_tcp_slave.c
    project/user/iobus/io_modules.c
    project/user/iobus/io_board.c
    project/user/algorithm/pls_prg.c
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

# Карта регистров (modbus_map.h) смотрит на сегменты таблицы через union:
# это классический type punning в embedded, но формально он требует
# отключить strict aliasing, иначе -Os в Release может «оптимизировать» чтение
target_compile_options(${CMAKE_PROJECT_NAME} PRIVATE -fno-strict-aliasing)

# Add linked libraries
target_link_libraries(${CMAKE_PROJECT_NAME}
    at32_workbench

    # Add user defined libraries
)
