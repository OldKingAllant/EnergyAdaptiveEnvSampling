#include "BlueNRG1_gpio.h"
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
#include "CriticalSection.h"
#include "Com.h"
#include "EvQueue.h"
#include "IntHandlerQueue.h"
#include "Assert.h"
#include "StringFormat.h"
#include "HumTempSensor.h"
#include "BleSensor.h"
#include "BatteryLevel.h"

BOOL Sleep(uint32_t _ms, EvQueue_WaitMode _wait_mode) {
    EvQueue_EventID ev_id = EvQueue_InsertEvent(_ms, 0, EvQueue_DoNothingCallback, NULL);
    if(EV_QUEUE_INVALID_EVENT == ev_id) {
        return FALSE;
    }

    EvQueue_WaitEvent(ev_id, _wait_mode);

    return TRUE;
}

volatile uint32_t curr_tick = 0;
IntHandlerQueue_CallbackReturnCode SystickCallback(IntHandlerQueue_HandlerCallbackUserdata _) {
    curr_tick++;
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

void BatteryUpdateCallback(EvQueue_EventCallbackUserData _update) {
    *((BOOL*)_update) = TRUE;
}

extern uint32_t sleepMode_selected[4];

int main() {
    SystemInit();

    CRITICAL_SECTION_BEGIN();
    StackProtector_InitChkGuard();
    StackProtector_FillStackDefaultValue(0xAA); // You don't want interrupts happening here
    CRITICAL_SECTION_END();

    SdkEvalLedInit(LED1);
    SdkEvalLedInit(LED2);
    SdkEvalI2CInit(I2C_FREQUENCY);
    HumTempSensor_Init();
    Battery_StartAdcClk();

    IntHandlerQueue_Init();
    IntHandlerQueue_AddHandler(INT_HANDLER_SYSTICK, 1, SystickCallback, NULL);
    IntHandlerQueue_AddHandler(INT_HANDLER_UART, 1, UartCallback, NULL);
    EvQueue_Init();

    Clock_Init();

    COM_Start(115200);
    COM_SetMode(COM_MODE_CHARS);

    if(!BleSensor_Init()) {
        COM_Printf("Bluetooth stack init failed\n");
        while (TRUE) {}
    }
    BleSensor_Tick();

    int32_t battery_level_mv = (int32_t)(Battery_GetLevel(10) * 1000.f);
    COM_Printf("Battery level: %d mV\n", battery_level_mv);

    BOOL battery_plugged = battery_level_mv > 3250;
    COM_Printf("Is plugged: %s\n", battery_plugged ? "TRUE" : "FALSE");

    Sleep(1, EV_QUEUE_WAIT_HALT);
    Sleep(5000, EV_QUEUE_WAIT_HALT);
    COM_Printf("========= START =========\n");

    SdkEvalLedOn(LED1);

    EvQueue_EventID temp_update_id = EV_QUEUE_INVALID_EVENT;

    while (TRUE) {
        HumTempSensor_Stop();
        COM_Printf("HTS221 off (advertising)\n");

        while (!BleSensor_IsConnected()) {
            BleSensor_Tick();
            if(BleSensor_IsConnected()) {
                break;
            }

            EvQueue_WaitMode wait_mode = BleSensor_GetDeepSleepDisable() ? EV_QUEUE_WAIT_HALT : EV_QUEUE_WAIT_SLEEP;
            Sleep(1000, wait_mode);
        }

        COM_Printf("CONNECTED!\n");

        HumTempSensor_Start();
        COM_Printf("HTS211 on\n");

        uint16_t prev_hum;
        int16_t prev_temp;
        HumTempSensor_GetDataBlocking(&prev_hum, &prev_temp);

        BleSensor_UpdateTemperature(prev_temp);
        BleSensor_UpdateHumidity(prev_hum);

        BOOL update_battery = TRUE;

        battery_level_mv = (int32_t)(Battery_GetLevel(10) * 1000.f);
        COM_Printf("Battery level: %d mV\n", battery_level_mv);

        BleSensor_UpdateBatteryLevel((uint16_t)battery_level_mv);
        battery_plugged = battery_level_mv > 3250;
        BleSensor_UpdateIsPlugged(battery_level_mv);

        while (BleSensor_IsConnected()) {
            BleSensor_Tick();

            uint32_t time_delta = HumTempSensor_GetOdrTimeDelta();
            if(HUM_TEMP_SENSOR_TIME_DELTA_INF == time_delta) {
                // This should not be possible
                COM_Printf("HumTempSensor_GetOdrTimeDelta() returned -1, continue with 1s delay\n");
                time_delta = 1000;
            }
            uint32_t start = EvQueue_GetTimestamp();
            EvQueue_WaitMode wait_mode = BleSensor_GetDeepSleepDisable() ? EV_QUEUE_WAIT_HALT : EV_QUEUE_WAIT_SLEEP;
            Sleep(time_delta, wait_mode);
            uint32_t elapsed = HAL_VTimerDiff_ms_sysT32(EvQueue_GetTimestamp(), start);
            COM_Printf("Sleep; elapsed %d ms, CPU_HALT counter: %d, WAKETIMER counter: %d\n", elapsed, 
                sleepMode_selected[SLEEPMODE_CPU_HALT], sleepMode_selected[SLEEPMODE_WAKETIMER]);

            if(!BleSensor_IsConnected()) {
                break;
            }

            uint16_t curr_hum;
            int16_t curr_temp;

            HumTempSensor_GetDataBlocking(&curr_hum, &curr_temp);

            BleSensor_UpdateTemperature(curr_temp);
            BleSensor_UpdateHumidity(curr_hum);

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

            if(update_battery) {
                battery_level_mv = (int32_t)(Battery_GetLevel(10) * 1000.f);
                COM_Printf("Battery level: %d mV\n", battery_level_mv);
                BleSensor_UpdateBatteryLevel((uint16_t)battery_level_mv);

                BOOL battery_plugged_now = battery_level_mv > 3250;
                if(battery_plugged_now != battery_plugged) {
                    BleSensor_UpdateIsPlugged(battery_plugged_now);
                    battery_plugged = battery_plugged_now;
                }

                update_battery = FALSE;
                temp_update_id = EvQueue_InsertEvent(3000, 0, BatteryUpdateCallback, (EvQueue_EventCallbackUserData)&update_battery);
            }

            prev_hum = curr_hum;
            prev_temp = curr_temp;
        }

        EvQueue_RemoveEvent(temp_update_id);

        if(!BleSensor_SetConnectable()) {
            COM_Printf("Could not restart advertising\n");
            while (TRUE) {}
        }
        COM_Printf("Set device connectable\n");
    }
}

__attribute__((noreturn)) void assert_fail() {
    const char ERR_MSG[] = "assert_fail() called";
    COM_Puts((const uint8_t*)ERR_MSG, sizeof(ERR_MSG));
    while (TRUE) {}
}

void Blue_Handler(void) {
    //SdkEvalLedToggle(LED1);
    RAL_Isr();
}