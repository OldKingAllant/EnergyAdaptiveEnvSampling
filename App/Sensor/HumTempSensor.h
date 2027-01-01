#ifndef HUM_TEMP_SENSOR_H
#define HUM_TEMP_SENSOR_H

#include "hal_types.h"
#include <stdint.h>

typedef enum {
    /// 1 Hz
    HUM_TEMP_ODR_1,
    /// 7 Hz
    HUM_TEMP_ODR_2,
    /// 12.5 KHz
    HUM_TEMP_ODR_3
} HumTempSensor_OdrLevel;

/// Delta on temperature used to switch to ODR level 2
/// For now set to 2 C
#define HUM_TEMP_SENSOR_ODR_LEVEL_DELTA1 20
/// Delta on temperature used to switch to ODR level 2
/// For now set to 4 C
#define HUM_TEMP_SENSOR_ODR_LEVEL_DELTA2 40

void HumTempSensor_Init();
BOOL HumTempSensor_IsInit();

BOOL HumTempSensor_GetData(uint16_t* _h, int16_t* _t);
/// Wait for data to be ready, then read
BOOL HumTempSensor_GetDataBlocking(uint16_t* _h, int16_t* _t);

BOOL HumTempSensor_SetOdrLevel(HumTempSensor_OdrLevel _level);
HumTempSensor_OdrLevel HumTempSensor_GetCurrOdrLevel();

#define HUM_TEMP_SENSOR_TIME_DELTA_INF ((uint32_t)-1)
uint32_t HumTempSensor_GetOdrTimeDelta();

BOOL HumTempSensor_SetOdrLevelFromDelta(int16_t _prev_t, int16_t _new_t);

void HumTempSensor_Stop();
void HumTempSensor_Start();

#endif