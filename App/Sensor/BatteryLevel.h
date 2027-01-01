#ifndef BATTERY_LEVEL_H
#define BATTERY_LEVEL_H

#include <stdint.h>

void Battery_StartAdcClk();
float Battery_GetLevel(uint32_t _num_reads);

#endif