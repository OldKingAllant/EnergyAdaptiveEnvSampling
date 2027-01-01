#include "HumTempSensor.h"

#include "HTS221.h"
#include "hal_types.h"
#include <ctype.h>
#include <stdint.h>
#include <stdlib.h>

BOOL                   g_is_init = FALSE;
HumTempSensor_OdrLevel g_odr_level = HUM_TEMP_ODR_1;

void HumTempSensor_Init() {
    // Good resolution with 4 sample average
    // while keeping power consumption around 1 uA if
    // the output rate is 1Hz
    HTS221_Set_AvgHT(NULL, HTS221_AVGH_4, HTS221_AVGT_4);
    // Start with only 1Hz, increment only if
    // temp delta is high
    HTS221_Set_Odr(NULL, HTS221_ODR_1HZ);
    // Set output regs to be updated only after
    // both their LSB and MSB have been read
    HTS221_Set_BduMode(NULL, HTS221_ENABLE);
    // Use heater to evaporate moisture if
    // humidity is high. I'll probably never use it
    HTS221_Set_HeaterState(NULL, HTS221_DISABLE);
    // Don't care about the interrupt. It only
    // tells us that new data is available. 
    // The sensor does not offer interesting features
    // like interrupt on threshold/delta
    HTS221_Set_IrqEnable(NULL, HTS221_DISABLE);
    // Start the sensor
    HTS221_Set_PowerDownMode(NULL, HTS221_RESET);
    HTS221_Activate(NULL);

    g_odr_level = HUM_TEMP_ODR_1;
    g_is_init = TRUE;
}

BOOL HumTempSensor_IsInit() {
    return g_is_init;
}

BOOL HumTempSensor_GetData(uint16_t* _h, int16_t* _t) {
    if(!g_is_init) {
        return FALSE;
    }
    uint16_t temp_h; 
    int16_t  temp_t;
    if(HTS221_Get_Measurement(NULL, &temp_h, &temp_t) == HTS221_ERROR) {
        return FALSE;
    }
    *_h = temp_h;
    *_t = temp_t;
    return TRUE;
}

BOOL HumTempSensor_GetDataBlocking(uint16_t* _h, int16_t* _t) {
    if(!g_is_init) {
        return FALSE;
    }
    HTS221_BitStatus_et ready;
    do {
        if(HTS221_ERROR == HTS221_IsMeasurementCompleted(NULL, &ready)) {
            return FALSE;
        }
    } while(HTS221_SET != ready);
    return HumTempSensor_GetData(_h, _t);
}

BOOL HumTempSensor_SetOdrLevel(HumTempSensor_OdrLevel _level) {
    if(!g_is_init) {
        return FALSE;
    }
    if(g_odr_level == _level) {
        return TRUE;
    }
    HTS221_Odr_et temp_odr;
    switch (_level) {
    case HUM_TEMP_ODR_1:
        temp_odr = HTS221_ODR_1HZ;
        break;
    case HUM_TEMP_ODR_2:
        temp_odr = HTS221_ODR_7HZ;
        break;
    case HUM_TEMP_ODR_3:
        temp_odr = HTS221_ODR_12_5HZ;
        break;
    default:
        return FALSE;
    }
    if(HTS221_ERROR == HTS221_Set_Odr(NULL, temp_odr)) {
        return FALSE;
    }
    g_odr_level = _level;
    return TRUE;
}

HumTempSensor_OdrLevel HumTempSensor_GetCurrOdrLevel() {
    return g_odr_level;
}

uint32_t HumTempSensor_GetOdrTimeDelta() {
    switch (g_odr_level) {
    case HUM_TEMP_ODR_1:
        return 1000;
    case HUM_TEMP_ODR_2:
        return 1000 / 7;
    case HUM_TEMP_ODR_3:
        return 80; // 1000 / 12.5
    default:
        return HUM_TEMP_SENSOR_TIME_DELTA_INF;
    }
}

BOOL HumTempSensor_SetOdrLevelFromDelta(int16_t _prev_t, int16_t _new_t) {
    if(!g_is_init) {
        return FALSE;
    }
    uint16_t abs_delta = (uint16_t)abs((int32_t)_prev_t - (int32_t)_new_t);
    if(HUM_TEMP_SENSOR_ODR_LEVEL_DELTA2 <= abs_delta) {
        return HumTempSensor_SetOdrLevel(HUM_TEMP_ODR_3);
    }
    else if(HUM_TEMP_SENSOR_ODR_LEVEL_DELTA1 <= abs_delta) {
        return HumTempSensor_SetOdrLevel(HUM_TEMP_ODR_2);
    }
    
    return HumTempSensor_SetOdrLevel(HUM_TEMP_ODR_1);
}

void HumTempSensor_Stop() {
    HTS221_Set_PowerDownMode(NULL, HTS221_SET);
}

void HumTempSensor_Start() {
    HTS221_Set_PowerDownMode(NULL, HTS221_RESET);
    HTS221_Activate(NULL);
}