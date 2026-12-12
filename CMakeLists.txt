cmake_minimum_required(VERSION 3.22)

#
# This file is generated only once,
# and is not re-generated if converter is called multiple times.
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
set(CMAKE_PROJECT_NAME EnergyAdaptiveEnvSampling)

set(CMAKE_VERBOSE_MAKEFILE ON)

# Enable compile command to ease indexing with e.g. clangd
set(CMAKE_EXPORT_COMPILE_COMMANDS TRUE)

# Core project settings
project(${CMAKE_PROJECT_NAME})
message("Build type: " ${CMAKE_BUILD_TYPE})

# Enable CMake support for ASM and C languages
enable_language(C ASM)

# Create an executable object type
add_executable(${CMAKE_PROJECT_NAME})

include_directories(
    SYSTEM
    "${CMAKE_SOURCE_DIR}/gnu-tools-stm32/arm-none-eabi/include"
)

set(LOADER_NAME "loader")
add_executable(${LOADER_NAME})

# Add STM32CubeMX generated sources
add_subdirectory(cmake/stm32cubemx)

# Link directories setup
target_link_directories(${CMAKE_PROJECT_NAME} PRIVATE
    # Add user defined library search paths
)

# Add sources to executable
target_sources(${CMAKE_PROJECT_NAME} PRIVATE
    # Add user sources here
)

# Add include paths
target_include_directories(${CMAKE_PROJECT_NAME} PRIVATE
    # Add user defined include paths
)

# Add project symbols (macros)
target_compile_definitions(${CMAKE_PROJECT_NAME} PRIVATE
    # Add user defined symbols
)

# Remove wrong libob.a library dependency when using cpp files
list(REMOVE_ITEM CMAKE_C_IMPLICIT_LINK_LIBRARIES ob)

# Add linked libraries
target_link_libraries(${CMAKE_PROJECT_NAME}
    bluenrg_drivers
)
###############################################

set(Loader_Src
    ${CMAKE_CURRENT_SOURCE_DIR}/flash_loader/loader.c
    ${CMAKE_CURRENT_SOURCE_DIR}/flash_loader/loader_trampoline.s
)

target_sources(${LOADER_NAME} PRIVATE ${Loader_Src})
target_link_libraries(${LOADER_NAME} bluenrg_drivers)

add_custom_command(
    TARGET ${CMAKE_PROJECT_NAME} POST_BUILD 
    COMMAND ${CMAKE_COMMAND} -E make_directory ${CMAKE_SOURCE_DIR}/temp_files
    COMMAND ${CMAKE_COMMAND} -E copy ${CMAKE_CURRENT_BINARY_DIR}/${CMAKE_PROJECT_NAME}.elf ${CMAKE_CURRENT_SOURCE_DIR}
    COMMAND ${CMAKE_CURRENT_SOURCE_DIR}/gnu-tools-stm32/bin/arm-none-eabi-objcopy.exe 
        -O binary ${CMAKE_CURRENT_SOURCE_DIR}/${CMAKE_PROJECT_NAME}.elf ${CMAKE_CURRENT_SOURCE_DIR}/${CMAKE_PROJECT_NAME}.bin
    COMMAND ${CMAKE_SOURCE_DIR}/Crc32Compute/Crc32Compute.exe ${CMAKE_CURRENT_SOURCE_DIR}/${CMAKE_PROJECT_NAME}.bin ${CMAKE_CURRENT_SOURCE_DIR}/temp_files/program_crc.gdb
    VERBATIM
)

add_custom_command(
    TARGET ${LOADER_NAME} POST_BUILD 
    COMMAND ${CMAKE_COMMAND} -E make_directory ${CMAKE_SOURCE_DIR}/temp_files
    COMMAND ${CMAKE_COMMAND} -E copy ${CMAKE_CURRENT_BINARY_DIR}/${LOADER_NAME}.elf ${CMAKE_CURRENT_SOURCE_DIR}
    COMMAND python ${CMAKE_CURRENT_SOURCE_DIR}/python_scripts/find_loader_function_bounds.py ${CMAKE_CURRENT_SOURCE_DIR}/gnu-tools-stm32/bin ${LOADER_NAME}.elf 
                ${CMAKE_CURRENT_SOURCE_DIR}/temp_files/LoaderFunctionBounds.gdb
    VERBATIM
)
