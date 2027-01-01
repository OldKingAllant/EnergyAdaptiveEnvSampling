#ifndef BLE_SENSOR_H
#define BLE_SENSOR_H

#include <stddef.h>
#include <stdint.h>
#include "hal_types.h"

#define BLE_STACK_TICK_INTERVAL_MS 100

BOOL BleSensor_Init();

BOOL BleSensor_UpdateTemperature(int16_t _t);
BOOL BleSensor_UpdateHumidity(uint16_t _h);

BOOL BleSensor_UpdateBatteryLevel(uint16_t _level);
BOOL BleSensor_UpdateIsPlugged(BOOL _is_plugged);

BOOL BleSensor_IsConnected();
BOOL BleSensor_SetConnectable();

BOOL BleSensor_GetUartEnable();
BOOL BleSensor_GetDeepSleepDisable();

void BleSensor_Tick();

#endif

