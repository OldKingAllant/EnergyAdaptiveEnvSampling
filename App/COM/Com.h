#ifndef COM_H 
#define COM_H

#include "BlueNRG1_uart.h"
#include <stdint.h>

void COM_Start(uint32_t _baud_rate);
void COM_Stop();

BOOL COM_IsEnabled();

typedef enum {
    COM_FAIL = 0,
    COM_SUCCESS = 1
} COM_OperationResult;

/// Send byte immediately, do not verify 
/// if the output buffer is ready or not
/// and wait till the UART is not busy.
/// Fails if COM is not enabled
COM_OperationResult COM_Send(uint8_t _byte);

/// Call this in UART_Handler to further process outgoing data
void COM_TX_Fifo_Empty();
/// Calll in UART_Handler to process received data
void COM_RX_Interrupt();

#endif

