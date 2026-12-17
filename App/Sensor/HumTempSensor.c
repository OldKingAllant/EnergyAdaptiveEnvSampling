#include "HumTempSensor.h"

#include "HTS221.h"
#include "hal_types.h"
#include <ctype.h>
#include <stdint.h>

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
}

BOOL HumTempSensor_GetData(uint16_t* _h, int16_t* _t) {
    uint16_t temp_h; 
    int16_t  temp_t;
    if(HTS221_Get_Measurement(NULL, &temp_h, &temp_t) == HTS221_ERROR) {
        return FALSE;
    }
    *_h = temp_h;
    *_t = temp_t;
    return TRUE;
}

void HumTempSensor_NextOdrLevel() {}
void HumTempSensor_PrevOdrLevel() {}