#include "Com.h"

#include "BlueNRG1.h"
#include "BlueNRG1_gpio.h"
#include "BlueNRG1_sysCtrl.h"
#include "BlueNRG1_uart.h"
#include "hal_types.h"
#include "misc.h"
#include <stdint.h>

///////////////////////////////////////////////////

/**
    Internal function definitions. Still exposed for
    manual control
 */

/// Enable UART and GPIO clock in sys_ctrl
void COM_EnableClock();
/// Disable ONLY the UART clock
void COM_DisableClock();
void COM_RedirectGPIO();

void COM_EnableInterrupt();
void COM_DisableInterrupt();

///////////////////////////////////////////////////

static BOOL g_com_enabled = FALSE;

#define UART_RX_PIN GPIO_Pin_11
#define UART_TX_PIN GPIO_Pin_8

__attribute__((always_inline)) inline void COM_EnableClock() {
    SysCtrl_PeripheralClockCmd(CLOCK_PERIPH_GPIO | CLOCK_PERIPH_UART, ENABLE);
}

__attribute__((always_inline)) inline void COM_DisableClock() {
    SysCtrl_PeripheralClockCmd(CLOCK_PERIPH_UART, DISABLE);
}

__attribute__((always_inline)) inline void COM_RedirectGPIO() {
    GPIO_InitType gpio;
    gpio.GPIO_HighPwr = DISABLE;
    gpio.GPIO_Pull = DISABLE;
    gpio.GPIO_Mode = Serial1_Mode;
    gpio.GPIO_Pin = UART_RX_PIN;
    GPIO_Init(&gpio);

    gpio.GPIO_Mode = Serial1_Mode;
    gpio.GPIO_Pin = UART_TX_PIN;
    GPIO_Init(&gpio);
}

__attribute__((always_inline)) inline void COM_EnableInterrupt() {
    NVIC_InitType nvic;
    nvic.NVIC_IRQChannelPreemptionPriority = LOW_PRIORITY;
    nvic.NVIC_IRQChannel = UART_IRQn;
    nvic.NVIC_IRQChannelCmd = ENABLE;
    NVIC_Init(&nvic);

    UART_ITConfig(UART_IT_RX | UART_IT_TXFE, ENABLE);
    UART_RxFifoIrqLevelConfig(FIFO_LEV_1_64);
}

__attribute__((always_inline)) inline void COM_DisableInterrupt() {
    NVIC_DisableIRQ(UART_IRQn);
    UART_ITConfig(UART_IT_RX | UART_IT_TXFE, DISABLE);
}

void COM_Start(uint32_t _baud_rate) {
    if(g_com_enabled) {
        return;
    }
    COM_EnableClock();
    COM_RedirectGPIO();

    UART_Oversampling(DISABLE);

    UART_InitType uart;
    uart.UART_BaudRate = _baud_rate;
    uart.UART_HardwareFlowControl = DISABLE;
    uart.UART_Mode = UART_Mode_Rx | UART_Mode_Tx;
    uart.UART_Parity = UART_Parity_Even;
    uart.UART_StopBits = UART_StopBits_1;
    uart.UART_WordLengthReceive = UART_WordLength_8b;
    uart.UART_WordLengthTransmit = UART_WordLength_8b;
    uart.UART_FifoEnable = ENABLE;
    UART_Init(&uart);

    COM_EnableInterrupt();

    UART_Cmd(ENABLE);
    g_com_enabled = TRUE;
}

void COM_Stop() {
    if(!g_com_enabled) {
        return;
    }
    UART_Cmd(DISABLE);
    COM_DisableInterrupt();
    UART_DeInit();
    COM_DisableClock();
    g_com_enabled = FALSE;
}

BOOL COM_IsEnabled() {
    return g_com_enabled;
}

COM_OperationResult COM_Send(uint8_t _byte) {
    if(!COM_IsEnabled()) {
        return COM_FAIL;
    }
    while (SET == UART_GetFlagStatus(UART_FLAG_TXFF)) {}
    UART_SendData((uint16_t)_byte);
    while (SET == UART_GetFlagStatus(UART_FLAG_BUSY)) {}
    return COM_SUCCESS;
}

void COM_TX_Fifo_Empty() {
    UART_ClearITPendingBit(UART_IT_TXFE);
}

void COM_RX_Interrupt() {
    FlagStatus fe = UART_GetFlagStatus(UART_FLAG_FE);
    UART_ClearFlag(UART_FLAG_FE);
    //FlagStatus oe = UART_GetFlagStatus(UART_FLAG_OE);
    if(SET == fe) {
        COM_Send('P');
    } else {
        int16_t data = UART_ReceiveData() & 0xFF;
        COM_Send((char)data);
    }
}