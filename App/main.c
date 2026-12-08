#include "bluenrg_x_device.h"

#include "core_cmFunc.h"
#include "hal_types.h"
#include "sleep.h"
#include "SDK_EVAL_Led.h"
#include "SDK_EVAL_Com.h"
#include "clock.h"
#include "BlueNRG1_uart.h"

#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

char __g_COM_buffer[256] = {};
int ComPrintf(const char* fmt, ...) {
    va_list params;
    va_start(params, fmt);
    int written = snprintf(__g_COM_buffer, sizeof(__g_COM_buffer), fmt, params);
    va_end(params);

    if(written < 0 || written > sizeof(__g_COM_buffer)) {
        return -1;
    }

    __disable_irq();
    for(size_t index = 0; (written) > index; index++) {
        while (TRUE == SdkEvalComUARTBusy() || FALSE == UART_GetFlagStatus(UART_FLAG_TXFE)) {}
        SdkEvalComIOSendData(__g_COM_buffer[index]);
    }
    __enable_irq();

    return 0;
}

int main() {
    SystemInit();

    SdkEvalLedInit(LED1);
    Clock_Init();

    UART_Oversampling(DISABLE);
    SdkEvalComUartInit(1200);
    SdkEvalComUartIrqConfig(TRUE);

    Clock_Wait(500);
    ComPrintf("========= START =========\n");

    while (1) {
        SdkEvalLedToggle(LED1);
        Clock_Wait(1000);
    }
}

void SysTick_Handler() {
    SysCount_Handler();
}

void UART_Handler() {
    if(RESET != UART_GetITStatus(UART_IT_RX)) {
        FlagStatus fe = UART_GetFlagStatus(UART_FLAG_FE);
        UART_ClearFlag(UART_FLAG_FE);
        //FlagStatus oe = UART_GetFlagStatus(UART_FLAG_OE);
        if(SET == fe) {
            SdkEvalComIOSendData('P');
        } else {
            int16_t data = UART_ReceiveData() & 0xFF;
            SdkEvalComIOSendData((char)data);
        }
    }
}
