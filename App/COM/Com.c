#include "Com.h"
#include "CriticalSection.h"
#include "EvQueue.h"
#include "StringFormat.h"

#include "BlueNRG1.h"
#include "BlueNRG1_gpio.h"
#include "BlueNRG1_sysCtrl.h"
#include "BlueNRG1_uart.h"
#include "hal_types.h"
#include "misc.h"

#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include <stdlib.h>
#include <stdarg.h>

///////////////////////////////////////////////////

/**
    Internal function definitions.
 */

/// Enable UART and GPIO clock in sys_ctrl
void COM_EnableClock();
/// Disable ONLY the UART clock
void COM_DisableClock();
void COM_RedirectGPIO();

void COM_EnableInterrupt();
void COM_DisableInterrupt();

static BOOL g_com_enabled                        = FALSE;
static COM_ProcessInputCallback g_input_callback = NULL;
static COM_Mode g_mode                           = COM_MODE_CHARS;
static COM_Error g_error                         = COM_ERROR_NONE;

static uint8_t g_recv_buffer[COM_RECV_BUFFER_SIZE];
static uint8_t g_send_buffer[COM_SEND_BUFFER_SIZE];

static uint32_t g_recv_head = 0;
static uint32_t g_recv_tail = 0;

static uint32_t g_send_head = 0;
static uint32_t g_send_tail = 0;

#define COM_IS_RECV_BUFFER_EMPTY (g_recv_head == g_recv_tail)
#define COM_IS_RECV_BUFFER_FULL (g_recv_head + 1 == g_recv_tail)

#define COM_IS_SEND_BUFFER_EMPTY (g_send_head == g_send_tail)
#define COM_IS_SEND_BUFFER_FULL (g_send_head + 1 == g_send_tail)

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

/// Quickly disable only the RX interrupt for a 'critical section' 
/// while working on COM state
__attribute__((always_inline)) inline void COM_DisableRecvInterrupt() {
    UART_ITConfig(UART_IT_RX, DISABLE);
}

/// Re-enable recv interrupt
__attribute__((always_inline)) inline void COM_EnableRecvInterrupt() {
    UART_ITConfig(UART_IT_RX, ENABLE);
}

/// Quickly disable only the TXFE interrupt for a 'critical section' 
/// while working on COM state
__attribute__((always_inline)) inline void COM_DisableTxFeInterrupt() {
    UART_ITConfig(UART_IT_TXFE, DISABLE);
}

/// Re-enable txfe interrupt
__attribute__((always_inline)) inline void COM_EnableTxFeInterrupt() {
    UART_ITConfig(UART_IT_TXFE, ENABLE);
}

void COM_SetErrorFlags(COM_Error _flags);

///////////////////////////////////////////////////

void COM_Start(uint32_t _baud_rate) {
    if(g_com_enabled) {
        return;
    }

    g_recv_head = 0;
    g_recv_tail = 0;
    g_send_head = 0;
    g_send_tail = 0;

    memset(g_recv_buffer, 0x00, COM_RECV_BUFFER_SIZE);
    memset(g_send_buffer, 0xAA, COM_SEND_BUFFER_SIZE);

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
    g_com_enabled = FALSE;
    UART_Cmd(DISABLE);
    COM_DisableInterrupt();
    UART_DeInit();
    COM_DisableClock();
}

BOOL COM_IsEnabled() {
    return g_com_enabled;
}

////////////////////////////////////////////////////////////////////////////////////
/// Send methods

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
    if(!COM_IsEnabled()) {
        return;
    }

    if(COM_IS_SEND_BUFFER_EMPTY) {
        UART_ClearITPendingBit(UART_IT_TXFE);
        return;
    }

    while (!COM_IS_SEND_BUFFER_EMPTY && RESET == UART_GetFlagStatus(UART_FLAG_TXFF)) {
        uint8_t curr_byte = g_send_buffer[g_send_tail++];
        UART_SendData((uint16_t)curr_byte);
        g_send_tail %= COM_SEND_BUFFER_SIZE;
    }
}

BOOL COM_IsSendIdle() {
    if(!COM_IsEnabled()) {
        return TRUE;
    }

    COM_DisableTxFeInterrupt();

    BOOL is_emtpy = COM_IS_SEND_BUFFER_EMPTY &&
        (RESET == UART_GetFlagStatus(UART_FLAG_BUSY)) &&
        (SET == UART_GetFlagStatus(UART_FLAG_TXFE));

    COM_EnableTxFeInterrupt();

    return is_emtpy;
}

COM_Error COM_FLush() {
    if(!COM_IsEnabled()) {
        return COM_ERROR_NOT_INIT;
    }

    while (!COM_IsSendIdle()) {
        WaitForInterrupt();
    }

    return COM_ERROR_NONE;
}

uint32_t COM_GetCurrentSendLen() {
    if(g_send_head >= g_send_tail) {
        return (g_send_head - g_send_tail);
    } else {
        return (COM_SEND_BUFFER_SIZE - g_send_tail) + g_send_head;
    }
}

/// Copy min(_len, COM_SEND_BUFFER_SIZE-COM_GetCurrentSendLen()) from _buf to 
/// the output buffer and return the number of copied bytes
uint32_t COM_CopyToSendBuffer(const uint8_t* _buf, uint32_t _len) {
    uint32_t curr_buf_size = COM_GetCurrentSendLen();
    uint32_t copy_upper_bound = COM_SEND_BUFFER_SIZE - curr_buf_size;
    uint32_t to_copy = (_len > copy_upper_bound) ? copy_upper_bound : _len;

    uint32_t copy_end = g_send_head + to_copy;

    if(copy_end > COM_SEND_BUFFER_SIZE) {
        uint32_t len_first_part = COM_SEND_BUFFER_SIZE - g_send_head;
        uint32_t len_second_part = (copy_end) - COM_SEND_BUFFER_SIZE;
        
        memcpy(g_send_buffer + g_send_head, _buf, len_first_part);
        memcpy(g_send_buffer, _buf + len_first_part, len_second_part);
    } else {
        memcpy(g_send_buffer + g_send_head, _buf, to_copy);
    }

    g_send_head += to_copy;
    g_send_head %= COM_SEND_BUFFER_SIZE;

    return to_copy;
}

COM_Error COM_PutsAsync(const uint8_t* _buf, uint32_t _len) {
    if(!COM_IsEnabled()) {
        return COM_ERROR_NOT_INIT;
    }

    if(0 == _len) {
        return COM_ERROR_NONE;
    }

    if(NULL == _buf) {
        return COM_ERROR_NULL_PTR;
    }

    while (_len) {
        // Disable TXFE int to allow
        // reading buffer head and tail
        COM_DisableTxFeInterrupt(); 

        while (COM_IS_SEND_BUFFER_FULL) {
            NVIC_SetPendingIRQ(UART_IRQn);
            COM_EnableTxFeInterrupt();
            WaitForInterrupt();
            // Redisable TXFE for buffer-buffer copy
            COM_DisableTxFeInterrupt();
        }

        // The TXFE interrupt may have been disabled,
        // but the manually set pending IRQ may 
        // be triggered as a separate interrupt,
        // so we will mask all interrupts just
        // to make sure
        CRITICAL_SECTION_BEGIN();
        uint32_t written = COM_CopyToSendBuffer(_buf, _len);
        _buf += written;
        _len -= written;
        CRITICAL_SECTION_END();
    }

    CRITICAL_SECTION_BEGIN();
    BOOL is_send_process_stopped = UART_GetFlagStatus(UART_FLAG_TXFE);

    if(is_send_process_stopped) {
        // Manually start output,
        // otherwise it will never start
        // on its own
        NVIC_SetPendingIRQ(UART_IRQn);
    }
    CRITICAL_SECTION_END();
    
    COM_EnableTxFeInterrupt();

    return COM_ERROR_NONE;
}

COM_Error COM_Puts(const uint8_t* _buf, uint32_t _len) {
    if(!COM_IsEnabled()) {
        return COM_ERROR_NOT_INIT;
    }

    if(0 == _len) {
        return COM_ERROR_NONE;
    }

    if(NULL == _buf) {
        return COM_ERROR_NULL_PTR;
    }

    COM_Error maybe_err = COM_PutsAsync(_buf, _len);
    maybe_err |= COM_FLush();

    return maybe_err;
}

COM_Error COM_PutcAsync(uint8_t _byte) {
    return COM_PutsAsync((const uint8_t*)&_byte, 1);
}

COM_Error COM_Putc(uint8_t _byte) {
    return COM_Puts((const uint8_t*)&_byte, 1);
}

char _g_COM_buffer[256] = {};
int COM_Printf(const char* fmt, ...) {
    va_list params;
    va_start(params, fmt);
    
    int written = FORMAT_vSnPrintf(_g_COM_buffer, sizeof(_g_COM_buffer), fmt, params);
    va_end(params);

    if(written < 0 || written > sizeof(_g_COM_buffer)) {
        return -1;
    }

    COM_Puts((uint8_t*)_g_COM_buffer, written);

    return 0;
}

/////////////////////////////////////////////////////////////////////
/// Receive methods

void COM_RX_Interrupt() {
    if(!COM_IsEnabled()) {
        return;
    }

    COM_Error any_error = COM_ERROR_NONE;
    if(
        UART_GetFlagStatus(UART_FLAG_FE) ||
        UART_GetFlagStatus(UART_FLAG_PE)
        ) {
        any_error |= COM_ERROR_CORRUPT;
    }
    UART_ClearFlag(UART_FLAG_FE | UART_FLAG_PE | UART_FLAG_BE);

    uint8_t data = (uint8_t)(UART_ReceiveData() & 0xFF);
    if(COM_MODE_CHARS == g_mode && 0 == (any_error & COM_ERROR_CORRUPT)) { 
        // We interpret input as chars and no errors occurred,
        // so we echo back to the sender
        COM_PutcAsync(data);
    }

    if(g_input_callback) {
        // Callback is set, do not use buffer
        g_input_callback(data, any_error);
        return;
    }

    // Buffered mode, simply ignore corrupt bytes
    if(COM_ERROR_CORRUPT == (any_error & COM_ERROR_CORRUPT)) {
        //COM_SetErrorFlags(any_error);
        return;
    }

    if(COM_IS_RECV_BUFFER_FULL) { // We're about to overwrite received data
        any_error |= COM_ERROR_INPUT_OVERRUN;
        g_recv_tail++; // Move tail, otherwise next time the input buffer is read
                       // we will read new data followed by old data
        if(g_recv_tail >= COM_RECV_BUFFER_SIZE) {
            g_recv_tail = 0;
        }
    }

    g_recv_buffer[g_recv_head++] = data;
    if(g_recv_head >= COM_RECV_BUFFER_SIZE) {
        g_recv_head = 0;
    }

    COM_SetErrorFlags(any_error);
}

/// Use only with interrupt disabled
uint32_t COM_GetCurrentRecvLen() {
    if(g_recv_head >= g_recv_tail) {
        return (g_recv_head - g_recv_tail);
    } else {
        return (COM_RECV_BUFFER_SIZE - g_recv_tail) + g_recv_head;
    }
}

COM_Error COM_RecvNonblocking(uint8_t* _buf, uint32_t _wanted_len, uint32_t* _actual_len) {
    if(!COM_IsEnabled()) {
        return COM_ERROR_NOT_INIT;
    }

    if(0 == _wanted_len) {
        return COM_ERROR_NONE;
    }

    if(NULL == _buf) {
        return COM_ERROR_NULL_PTR;
    }

    COM_DisableRecvInterrupt();

    if(COM_IS_RECV_BUFFER_EMPTY) {
        *_actual_len = 0;
        return COM_ERROR_NONE;
    }

    COM_Error curr_error = g_error;

    g_error = COM_ERROR_NONE;

    uint32_t curr_len = COM_GetCurrentRecvLen();
    uint32_t to_read = (_wanted_len > curr_len) ? curr_len : _wanted_len;
    uint32_t end_pos = g_recv_tail + to_read;

    if(end_pos > COM_RECV_BUFFER_SIZE) {
        uint32_t len_first_part = COM_RECV_BUFFER_SIZE - g_recv_tail;
        uint32_t len_second_part = (end_pos) - COM_RECV_BUFFER_SIZE;
        memcpy(_buf, g_recv_buffer + g_recv_tail, len_first_part);
        memcpy(_buf + len_first_part, g_recv_buffer, len_second_part);
    } else {
        memcpy(_buf, g_recv_buffer + g_recv_tail, to_read);
    }
    *_actual_len += to_read;

    g_recv_tail += to_read;
    g_recv_tail %= COM_RECV_BUFFER_SIZE;

    COM_EnableRecvInterrupt();

    return curr_error;
}

void COM_RecvTimeoutCallback(EvQueue_EventCallbackUserData _flag_ptr) {
    BOOL* flag = (BOOL*)_flag_ptr;
    *flag = TRUE;
}

COM_Error COM_RecvBlocking(uint8_t* _buf, uint32_t _wanted_len, uint32_t* _actual_len, uint32_t _timeout) {
    if(!COM_IsEnabled()) {
        return COM_ERROR_NOT_INIT;
    }

    if(0 == _wanted_len) {
        return COM_ERROR_NONE;
    }

    if(NULL == _buf) {
        return COM_ERROR_NULL_PTR;
    }

    COM_Error any_error = COM_RecvNonblocking(_buf, _wanted_len, _actual_len);
    if(*_actual_len == _wanted_len) {
        return any_error;
    }

    _buf += *_actual_len;
    _wanted_len -= *_actual_len;

    BOOL timeout_flag = FALSE;
    EvQueue_EventID ev_id = EvQueue_InsertEvent(_timeout, 1, COM_RecvTimeoutCallback, (EvQueue_EventCallbackUserData)&timeout_flag);
    if(EV_QUEUE_INVALID_EVENT == ev_id) {
        return any_error | COM_ERROR_EVENT_ERROR;
    }

    while (!timeout_flag) {
        WaitForInterrupt();

        any_error |= COM_RecvNonblocking(_buf, _wanted_len, _actual_len);
        if(*_actual_len == _wanted_len) {
            break;
        }

        _buf += *_actual_len;
        _wanted_len -= *_actual_len;
    }

    if(!timeout_flag) {
        EvQueue_RemoveEvent(ev_id);
    }

    return any_error;
}

///////////////////////////////////////////////////////

/*
    Setters/getters
*/

COM_ProcessInputCallback COM_GetInputCallback() {
    return g_input_callback;
}

void COM_SetInputCallback(COM_ProcessInputCallback _callback) {
    g_input_callback = _callback;
}

COM_Mode COM_GetMode() {
    return g_mode;
}

void COM_SetMode(COM_Mode _mode) {
    g_mode = _mode;
}

COM_Error COM_GetErrors() {
    return g_error;
}

COM_Error COM_GetErrorFlags(COM_Error _flags) {
    return g_error & _flags;
}

void COM_ClearErrorFlags(COM_Error _flags) {
    g_error &= ~_flags;
}

void COM_SetErrorFlags(COM_Error _flags) {
    g_error |= _flags;
}

///////////////////////////////////////////////////////