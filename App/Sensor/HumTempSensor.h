#ifndef HUM_TEMP_SENSOR_H
#define HUM_TEMP_SENSOR_H

#include "hal_types.h"
#include <stdint.h>

void HumTempSensor_Init();

BOOL HumTempSensor_GetData(uint16_t* _h, int16_t* _t);
void HumTempSensor_NextOdrLevel();
void HumTempSensor_PrevOdrLevel();

#endif