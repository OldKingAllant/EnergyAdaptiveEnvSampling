#include "StackProtection.h"
#include "CriticalSection.h"
#include "clock.h"
#include "core_cmFunc.h"
#include "core_cmInstr.h"
#include "hal_types.h"

#include "bluenrg_x_device.h"
#include "BlueNRG1_conf.h"

#include "SDK_EVAL_Led.h"

#include <stdint.h>

// Reuse variable put at the end of the stack by the linker, 
// used by the init code in system_bluenrg1.c.
// I first thought I could add one variable myself, but
// it turns out that the linker does not assign a
// value to the variable, but puts the variable
// at the end of the stack, so you use its 
// address as value. Adding a new variable
// would either move the original (very bad)
// or simpy put our variable in the wrong position
extern uint32_t _estack;
// Put at the end of the stack by the linker
extern uint32_t _sstack;

static StackProtector_StackChkFailCallback g_stack_chk_fail_callback;
static uint8_t g_stack_chk_fail_stack[256];
StackProtector_StackCheckGuard __stack_chk_guard = (StackProtector_StackCheckGuard)0xdeadbeef;

#if ((HS_SPEED_XTAL == HS_SPEED_XTAL_32MHZ)&&(FORCE_CORE_TO_16MHZ != 1))
  #define SYSCLK_FREQ 	32000000            /* System clock frequency */ 
#elif (HS_SPEED_XTAL == HS_SPEED_XTAL_16MHZ)||(FORCE_CORE_TO_16MHZ == 1)
   #define SYSCLK_FREQ 	16000000            /* System clock frequency */ 
#endif

const uint32_t g_CLOCKS_MS = SYSCLK_FREQ / 1000;
const uint32_t g_BLINK_HALF_PERIOD = g_CLOCKS_MS * 10;

__attribute__((noreturn)) void StackProtector_DefaultChkFailCallback() {
    SysTick_Config(g_BLINK_HALF_PERIOD - 1);
    while (TRUE) {
        WaitForInterrupt();
        const uint32_t systick_countflag = SysTick->CTRL & SysTick_CTRL_COUNTFLAG_Msk;
        if(0 != systick_countflag) {
            SdkEvalLedToggle(LED2);
        }
    }
}

void StackProtector_SetChkFailCallback(StackProtector_StackChkFailCallback _callback) {
    g_stack_chk_fail_callback = _callback;
}

void StackProtector_InitChkGuard() {
    g_stack_chk_fail_callback = StackProtector_DefaultChkFailCallback;
}

__attribute__((noreturn)) void __stack_chk_fail(void) {
    __disable_irq();
    CONTROL_Type control_reg;
    control_reg.w = __get_CONTROL();
    control_reg.b.SPSEL = 1;
    __set_CONTROL(control_reg.w);
    __set_PSP((uint32_t)(g_stack_chk_fail_stack + sizeof(g_stack_chk_fail_stack)));
    __ISB();
    g_stack_chk_fail_callback();
}

void StackProtector_FillStackDefaultValue(uint8_t _value) {
    CONTROL_Type control_reg;
    control_reg.w = __get_CONTROL();
    uint32_t curr_sp = 0;
    if(1 == control_reg.b.SPSEL) {
        curr_sp = __get_PSP(); 
    } else {
        curr_sp = __get_MSP();
    }
    uint8_t* stack_ptr = (uint8_t*)(void (*)(void))(&_sstack);
    uint8_t* fill_end = (uint8_t*)(curr_sp - 1);
    while (stack_ptr <= fill_end) {
        *stack_ptr++ = _value;
    }
}