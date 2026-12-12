#ifndef CRITICAL_SECTION_H
#define CRITICAL_SECTION_H

#include <bluenrg_x_device.h>

void EnterCriticalSection();
void ExitCriticalSection();

#define CRITICAL_SECTION_BEGIN() EnterCriticalSection()
#define CRITICAL_SECTION_END() ExitCriticalSection()

void WaitForInterrupt();

#endif