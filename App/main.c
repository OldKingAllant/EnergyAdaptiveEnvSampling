#include "SDK_EVAL_Config.h"
#include "bluenrg1_stack.h"
#include "bluenrg_x_device.h"

#include "core_cmFunc.h"
#include "core_cmInstr.h"
#include "hal_types.h"
#include "sleep.h"
#include "SDK_EVAL_Led.h"
#include "SDK_EVAL_I2C.h"
#include "clock.h"
#include "BlueNRG1_uart.h"
#include "bluenrg1_api.h"

#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

#include "StackProtection.h"
#include "Com.h"
#include "EvQueue.h"
#include "IntHandlerQueue.h"
#include "Assert.h"
#include "StringFormat.h"
#include "HumTempSensor.h"
#include "BleSensor.h"

BOOL Sleep(uint32_t _ms) {
    EvQueue_EventID ev_id = EvQueue_InsertEvent(_ms, 0, EvQueue_DoNothingCallback, NULL);
    if(EV_QUEUE_INVALID_EVENT == ev_id) {
        return FALSE;
    }

    EvQueue_WaitEvent(ev_id);
    return TRUE;
}

IntHandlerQueue_CallbackReturnCode SystickCallback(IntHandlerQueue_HandlerCallbackUserdata _) {
    SysCount_Handler();
    //EvQueue_Step();
    return INT_HANDLER_CALLBACK_CONTINUE_SEARCH;
}

IntHandlerQueue_CallbackReturnCode UartCallback(IntHandlerQueue_HandlerCallbackUserdata _) {
    if(RESET != UART_GetITStatus(UART_IT_TXFE)) {
        COM_TX_Fifo_Empty();
    }
    else if(RESET != UART_GetITStatus(UART_IT_RX)) {
        COM_RX_Interrupt();
    } 
    else {
        // Should be caused by a wakeup signal 
        // from COM_PutsAsync
        COM_TX_Fifo_Empty();
    }
    return INT_HANDLER_CALLBACK_CONTINUE_SEARCH;
}

#define I2C_FREQUENCY 100000

int main() {
    SystemInit();

    StackProtector_InitChkGuard();
    StackProtector_FillStackDefaultValue(0xAA);

    SdkEvalLedInit(LED1);
    SdkEvalLedInit(LED2);
    SdkEvalI2CInit(I2C_FREQUENCY);
    HumTempSensor_Init();
    Clock_Init();

    IntHandlerQueue_Init();
    IntHandlerQueue_AddHandler(INT_HANDLER_SYSTICK, 1, SystickCallback, NULL);
    IntHandlerQueue_AddHandler(INT_HANDLER_UART, 1, UartCallback, NULL);
    EvQueue_Init();

    BleSensor_Init();

    BTLE_StackTick();

    COM_Start(115200);
    COM_SetMode(COM_MODE_CHARS);

    Sleep(500);
    COM_Printf("========= START =========\n");
    
    while (!BleSensor_IsConnected()) {
        SdkEvalLedToggle(LED1);
        Sleep(1000);
    }

    uint16_t prev_hum;
    int16_t prev_temp;
    HumTempSensor_GetDataBlocking(&prev_hum, &prev_temp);

    while (TRUE) {
        SdkEvalLedToggle(LED1);

        uint32_t time_delta = HumTempSensor_GetOdrTimeDelta();
        if(HUM_TEMP_SENSOR_TIME_DELTA_INF == time_delta) {
            // This should not be possible
            COM_Printf("HumTempSensor_GetOdrTimeDelta() returned -1, continue with 1s delay\n");
            time_delta = 1000;
        }
        Sleep(time_delta);

        uint16_t curr_hum;
        int16_t curr_temp;

        HumTempSensor_GetDataBlocking(&curr_hum, &curr_temp);
        uint16_t h_int = curr_hum / 10;
        uint16_t h_fract = curr_hum % 10;
        uint16_t t_int = curr_temp / 10;
        uint16_t t_fract = curr_temp % 10;
        COM_Printf("Sensor data: T = %d.%d Humidity = %d.%d%%\n", t_int, t_fract, h_int, h_fract);

        HumTempSensor_OdrLevel curr_level = HumTempSensor_GetCurrOdrLevel();
        HumTempSensor_SetOdrLevelFromDelta(prev_temp, curr_temp);
        if(HumTempSensor_GetCurrOdrLevel() != curr_level) {
            COM_Printf("Odr level changed: %d to %d\n", curr_level, HumTempSensor_GetCurrOdrLevel());
        }

        prev_hum = curr_hum;
        prev_temp = curr_temp;
    }
}

__attribute__((noreturn)) void assert_fail() {
    const char ERR_MSG[] = "assert_fail() called";
    COM_Puts((const uint8_t*)ERR_MSG, sizeof(ERR_MSG));
    while (TRUE) {}
}

void Blue_Handler(void) {
    RAL_Isr();
}