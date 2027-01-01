cmake_minimum_required(VERSION 3.22)
# Enable CMake support for ASM and C languages
enable_language(C ASM)
# STM32CubeMX generated symbols (macros)
set(MX_Defines_Syms
	USE_HAL_DRIVER 
	HS_SPEED_XTAL=HS_SPEED_XTAL_32MHZ
    LS_SOURCE=LS_SOURCE_EXTERNAL_32KHZ
    SMPS_INDUCTOR=SMPS_INDUCTOR_10uH
    BLUENRG_TILE
    BLE_STACK_CONFIGURATION=BLE_STACK_BASIC_CONFIGURATION 
    CONTEXT_SAVE_V2
    $<$<CONFIG:Debug>:DEBUG>
)

# STM32CubeMX generated include paths
set(MX_Include_Dirs
    ${CMAKE_CURRENT_SOURCE_DIR}/../../Library/CMSIS/Device/ST/BlueNRG1/Include
    ${CMAKE_CURRENT_SOURCE_DIR}/../../Library/CMSIS/Include
    ${CMAKE_CURRENT_SOURCE_DIR}/../../Library/hal/inc
    ${CMAKE_CURRENT_SOURCE_DIR}/../../Library/BlueNRG1_Periph_Driver/inc
    ${CMAKE_CURRENT_SOURCE_DIR}/../../Library/SDK_Eval_BlueNRG1/inc
    ${CMAKE_CURRENT_SOURCE_DIR}/../../Library/Bluetooth_LE/inc
    ${CMAKE_CURRENT_SOURCE_DIR}/../../Library/BLE_Application/layers_inc
    ${CMAKE_CURRENT_SOURCE_DIR}/../../gnu-tools-stm32/arm-none-eabi/include
)

# STM32CubeMX generated application sources
set(MX_Application_Inc_Dirs
    ${CMAKE_CURRENT_SOURCE_DIR}/../../App/COM
    ${CMAKE_CURRENT_SOURCE_DIR}/../../App/Util
    ${CMAKE_CURRENT_SOURCE_DIR}/../../App/EventQueue
    ${CMAKE_CURRENT_SOURCE_DIR}/../../App/MUX
    ${CMAKE_CURRENT_SOURCE_DIR}/../../App/Sensor
    ${CMAKE_CURRENT_SOURCE_DIR}/../../App/BLE
)
set(MX_Application_Src
    ${CMAKE_CURRENT_SOURCE_DIR}/../../App/main.c
    ${CMAKE_CURRENT_SOURCE_DIR}/../../App/COM/Com.c
    ${CMAKE_CURRENT_SOURCE_DIR}/../../App/EventQueue/EvQueue.c
    ${CMAKE_CURRENT_SOURCE_DIR}/../../App/EventQueue/IntHandlerQueue.c
    ${CMAKE_CURRENT_SOURCE_DIR}/../../App/MUX/CriticalSection.c
    ${CMAKE_CURRENT_SOURCE_DIR}/../../App/Util/StackProtection.c
    ${CMAKE_CURRENT_SOURCE_DIR}/../../App/Util/StringFormat.c
    ${CMAKE_CURRENT_SOURCE_DIR}/../../App/Sensor/HumTempSensor.c
    ${CMAKE_CURRENT_SOURCE_DIR}/../../App/Sensor/BatteryLevel.c
    ${CMAKE_CURRENT_SOURCE_DIR}/../../App/BLE/BleSensor.c
)

# STM32 HAL/LL Drivers
set(STM32_Drivers_Src
    ${CMAKE_CURRENT_SOURCE_DIR}/../../Library/CMSIS/Device/ST/BlueNRG1/Source/system_bluenrg1.c
    ${CMAKE_CURRENT_SOURCE_DIR}/../../Library/BlueNRG1_Periph_Driver/src/BlueNRG1_sysCtrl.c
    ${CMAKE_CURRENT_SOURCE_DIR}/../../Library/hal/src/context_switch.s
    ${CMAKE_CURRENT_SOURCE_DIR}/../../Library/hal/src/miscutil.c
    ${CMAKE_CURRENT_SOURCE_DIR}/../../Library/hal/src/sleep.c
    ${CMAKE_CURRENT_SOURCE_DIR}/../../Library/SDK_Eval_BlueNRG1/src/SDK_EVAL_Led.c
    ${CMAKE_CURRENT_SOURCE_DIR}/../../Library/SDK_Eval_BlueNRG1/src/SDK_EVAL_I2C.c
    ${CMAKE_CURRENT_SOURCE_DIR}/../../Library/BlueNRG1_Periph_Driver/src/BlueNRG1_gpio.c
    ${CMAKE_CURRENT_SOURCE_DIR}/../../Library/BlueNRG1_Periph_Driver/src/misc.c
    ${CMAKE_CURRENT_SOURCE_DIR}/../../Library/hal/src/clock.c
    ${CMAKE_CURRENT_SOURCE_DIR}/../../Library/BlueNRG1_Periph_Driver/src/BlueNRG1_flash.c
    ${CMAKE_CURRENT_SOURCE_DIR}/../../Library/BlueNRG1_Periph_Driver/src/BlueNRG1_uart.c
    ${CMAKE_CURRENT_SOURCE_DIR}/../../Library/BlueNRG1_Periph_Driver/src/BlueNRG1_i2c.c
    ${CMAKE_CURRENT_SOURCE_DIR}/../../Library/BlueNRG1_Periph_Driver/src/BlueNRG1_pka.c
    ${CMAKE_CURRENT_SOURCE_DIR}/../../Library/BlueNRG1_Periph_Driver/src/BlueNRG1_adc.c
    ${CMAKE_CURRENT_SOURCE_DIR}/../../Library/SDK_Eval_BlueNRG1/src/HTS221.c
    ${CMAKE_CURRENT_SOURCE_DIR}/../../Library/hal/src/osal.c
    ${CMAKE_CURRENT_SOURCE_DIR}/../../Library/Bluetooth_LE/src/stack_user_cfg.c
)

# Drivers Midllewares



# Link directories setup
set(MX_LINK_DIRS

)
# Project static libraries
set(MX_LINK_LIBS 
    STM32_Drivers
    ${TOOLCHAIN_LINK_LIBRARIES}
    
)
# Interface library for includes and symbols
add_library(bluenrg_drivers INTERFACE)
target_include_directories(bluenrg_drivers INTERFACE ${MX_Include_Dirs})
target_compile_definitions(bluenrg_drivers INTERFACE ${MX_Defines_Syms})

# Create STM32_Drivers static library
add_library(STM32_Drivers OBJECT)
target_sources(STM32_Drivers PRIVATE ${STM32_Drivers_Src})
target_link_libraries(STM32_Drivers PUBLIC bluenrg_drivers)


# Add STM32CubeMX generated application sources to the project
target_sources(${CMAKE_PROJECT_NAME} PRIVATE ${MX_Application_Src})
target_include_directories(${CMAKE_PROJECT_NAME} PRIVATE ${MX_Application_Inc_Dirs})

# Link directories setup
target_link_directories(${CMAKE_PROJECT_NAME} PRIVATE ${MX_LINK_DIRS})
target_link_directories(${CMAKE_PROJECT_NAME} PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../../Library/cryptolib)
target_link_directories(${CMAKE_PROJECT_NAME} PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../../Library/Bluetooth_LE/library)

# Add libraries to the project
target_link_libraries(${CMAKE_PROJECT_NAME} ${MX_LINK_LIBS} crypto bluenrg1_stack)

# Add the map file to the list of files to be removed with 'clean' target
set_target_properties(${CMAKE_PROJECT_NAME} PROPERTIES ADDITIONAL_CLEAN_FILES ${CMAKE_PROJECT_NAME}.map)

target_compile_options(${CMAKE_PROJECT_NAME} PRIVATE -fstack-protector-strong)

target_link_options(${CMAKE_PROJECT_NAME} PRIVATE -Wl,-Map=${CMAKE_PROJECT_NAME}.map -Wl,--gc-sections)
target_link_options(${CMAKE_PROJECT_NAME} PRIVATE "SHELL:-T ${CMAKE_SOURCE_DIR}/BlueNRG2.ld")

target_compile_definitions(${CMAKE_PROJECT_NAME} INTERFACE ${MX_Defines_Syms})

#######################################################

target_link_directories(${LOADER_NAME} PRIVATE ${MX_LINK_DIRS})
target_link_libraries(${LOADER_NAME} ${MX_LINK_LIBS})
set_target_properties(${LOADER_NAME} PROPERTIES ADDITIONAL_CLEAN_FILES ${LOADER_NAME}.map)

target_link_options(${LOADER_NAME} PRIVATE -Wl,-Map=${LOADER_NAME}.map -Wl,--gc-sections)
target_link_options(${LOADER_NAME} PRIVATE "SHELL:-T ${CMAKE_SOURCE_DIR}/LOADER.ld")
target_link_options(${LOADER_NAME} PRIVATE "-Wl,-u,MassErase")
target_link_options(${LOADER_NAME} PRIVATE "-Wl,-u,Write")
target_link_options(${LOADER_NAME} PRIVATE "-Wl,-u,SectorErase")
target_link_options(${LOADER_NAME} PRIVATE "-Wl,-u,fallback")
target_link_options(${LOADER_NAME} PRIVATE "-Wl,-u,Checksum")
target_link_options(${LOADER_NAME} PRIVATE "-Wl,-u,WriteFlash")
target_link_options(${LOADER_NAME} PRIVATE "-Wl,-u,write_sector_buffer")

target_compile_definitions(${LOADER_NAME} INTERFACE ${MX_Defines_Syms})

# Validate that STM32CubeMX code is compatible with C standard
if((CMAKE_C_STANDARD EQUAL 90) OR (CMAKE_C_STANDARD EQUAL 99))
    message(ERROR "Generated code requires C11 or higher")
endif()
