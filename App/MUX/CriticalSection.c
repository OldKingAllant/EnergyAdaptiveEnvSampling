#include "CriticalSection.h"
#include "core_cmFunc.h"
#include <stdint.h>

static uint32_t g_primask = 0;
static uint32_t g_depth = 0;

void EnterCriticalSection() {
    g_depth++;
    if(g_depth > 1) {
        return;
    }
    g_primask = __get_PRIMASK();
    __disable_irq();
}

void ExitCriticalSection() {
    if(0 == g_depth) {
        return;
    }
    g_depth--;
    if(g_depth > 0) {
        return;
    }
    __set_PRIMASK(g_primask);
    __enable_irq();
}

void WaitForInterrupt() {
    /* Store the watchdog configuration and the disable it to avoid reset during CPU halt. */
    uint32_t WDG_CR_saved = WDG->CR;
    WDG->CR = 0;
    
    /* Wait for interrupt is called: the core execution is halted until an event occurs. */
    __WFI();
    
    /* Restore the watchdog functionality. */
    WDG->CR= WDG_CR_saved;
}