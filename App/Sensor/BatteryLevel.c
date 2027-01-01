#include "BatteryLevel.h"

#include "BlueNRG1_adc.h"
#include "BlueNRG1_sysCtrl.h"
#include "bluenrg_x_device.h"
#include "hal_types.h"
#include <stdint.h>

void Battery_StartAdcClk() {
    SysCtrl_PeripheralClockCmd(CLOCK_PERIPH_ADC, ENABLE);
}

void Battery_StartAdc() {
    ADC_InitType adc;
    adc.ADC_OSR = ADC_OSR_100;
    adc.ADC_Attenuation = ADC_Attenuation_9dB54;
    adc.ADC_ConversionMode = ADC_ConversionMode_Single;
    adc.ADC_ReferenceVoltage = ADC_ReferenceVoltage_0V6;
    adc.ADC_Input = ADC_Input_BattSensor;
    ADC_Init(&adc);
    ADC_Cmd(ENABLE);
}

void Battery_StopAdc() {
    ADC_Cmd(DISABLE);
}

#define BATTERY_ADC_START_WAIT 5000

float Battery_GetLevel(uint32_t _num_reads) {
    Battery_StartAdc();

    uint32_t wait_cycles = BATTERY_ADC_START_WAIT;
    while (wait_cycles--) {} // Wait a few thousand cycles

    uint32_t curr_num_reads = _num_reads;
    float battery_level = .0f;
    while (curr_num_reads--) {
        battery_level += ADC_ConvertBatterySensor(ADC_GetRawData(), ADC_ReferenceVoltage_0V6);
    }
    battery_level /= _num_reads;

    Battery_StopAdc();

    return battery_level;
}