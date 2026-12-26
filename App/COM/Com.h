#ifndef COM_H 
#define COM_H

#include "BlueNRG1_uart.h"
#include <stdint.h>

///////////////////////////////////

/*
    Type definitions
*/

typedef enum {
    COM_FAIL = 0,
    COM_SUCCESS = 1
} COM_OperationResult;

typedef enum {
    /// Received bytes are considered chars. For now the effect
    /// consists in each char being echoed back to the sender
    COM_MODE_CHARS, 
    /// Received bytes are considered raw and not directly processed
    COM_MODE_BYTES
} COM_Mode;

typedef enum {
    COM_ERROR_NONE    = 0,
    /// In the input callback, this means that the current byte
    /// is corrupted (framing error, parity error, ...). 
    /// Not set when malformed bytes are automatically dropped
    COM_ERROR_CORRUPT = 1,
    /// In the input callback, this means that the current byte
    /// overwrote another received byte. Otherwise it means 
    /// that some bytes in the receive buffer have been
    /// dropped to make space for new data
    COM_ERROR_INPUT_OVERRUN  = 2,
    /// Some bytes in the output buffer have been overwritten
    COM_ERROR_OUTPUT_OVERRUN = 4,
    /// Tried to use a function while not init
    COM_ERROR_NOT_INIT = 8,
    /// Blocking function went in timeout
    COM_ERROR_TIMEOUT = 16,
    /// Could not create an event
    COM_ERROR_EVENT_ERROR = 32,
    /// Passed NULL ptr to a function
    COM_ERROR_NULL_PTR = 64
} COM_Error;

/// Callback for received data. Params are the received byte
/// and any associated error
typedef void(*COM_ProcessInputCallback)(uint8_t, COM_Error);

///////////////////////////////////

/// Define before #includ'ing this file to
/// set a different buffer size

#ifndef COM_RECV_BUFFER_SIZE
    #define COM_RECV_BUFFER_SIZE 256
#endif

#ifndef COM_SEND_BUFFER_SIZE
    #define COM_SEND_BUFFER_SIZE 256
#endif

/*
    Public functions
*/

void COM_Start(uint32_t _baud_rate);
void COM_Stop();

BOOL COM_IsEnabled();

/// Send byte immediately, do not verify 
/// if the output buffer is ready or not
/// and wait till the UART is not busy.
/// Fails if COM is not enabled
COM_OperationResult COM_Send(uint8_t _byte);

/// Call this in UART_Handler to further process outgoing data
void COM_TX_Fifo_Empty();
/// Calll in UART_Handler to process received data
void COM_RX_Interrupt();

COM_ProcessInputCallback COM_GetInputCallback();
/// Set custom callback for when data is received.
/// In CHARS mode, errored data is not echoed.
/// If no callback is set, errored data is dropped
void COM_SetInputCallback(COM_ProcessInputCallback _callback);

COM_Mode COM_GetMode();
void COM_SetMode(COM_Mode _mode);

/// Get current error status. Valid only for
/// input/output buffers. 
COM_Error COM_GetErrors();
/// Get status of specified error flags
COM_Error COM_GetErrorFlags(COM_Error _flags);
/// Reset specified error flags
void COM_ClearErrorFlags(COM_Error _flags);

/// Read up to _wanted_len bytes from the input buffer without waiting for it
/// to actually fill up. _actual_len is not substituted with the number of read
/// bytes, but it is instead accumulated. Clears error flags
COM_Error COM_RecvNonblocking(uint8_t* _buf, uint32_t _wanted_len, uint32_t* _actual_len);

/// Read _wanted_len bytes, block until either all are recived or timer expires. Clears
/// error flags
COM_Error COM_RecvBlocking(uint8_t* _buf, uint32_t _wanted_len, uint32_t* _actual_len, uint32_t _timeout);

/// Return TRUE if all bytes have been sent
BOOL COM_IsSendIdle();

/// Wait for all bytes to be sent
COM_Error COM_Flush();

/// Send entire buffer asynchronously. Make sure that 
/// interrupts are enabled
COM_Error COM_PutsAsync(const uint8_t* _buf, uint32_t _len);

COM_Error COM_Puts(const uint8_t* _buf, uint32_t _len);

COM_Error COM_PutcAsync(uint8_t _byte);

COM_Error COM_Putc(uint8_t _byte);

int COM_Printf(const char* fmt, ...) __attribute__((format(printf, 1, 2)));

#endif

