#ifndef INT_HANDLER_QUEUE
#define INT_HANDLER_QUEUE

#include "BlueNRG1.h"
#include "hal_types.h"
#include <stddef.h>
#include <stdint.h>

/**
    Simple queue for IRQ handling. Each supported IRQ
    has its own queue ordered by priority and each ISR
    is called in order starting from higher to lower priority.
    Each ISR can also return INT_HANDLER_CALLBACK_STOP_SEARCH
    to block the execution of following ISR in the queue.

    Currently, all ISR are executed on the same stack as
    the main task. Since we are currently allocating
    3 KB to the stack, this should not be a problem,
    but it is something to keep in mind.

    Also, if it becomes a problem, the solution is unlikely
    to be simply use a different stack, given that
    we have 24 KB of RAM to go around, and a lot
    of it will be used by the BLE stack
 */

typedef uint32_t IntHandlerQueue_HandlerID;

typedef void* IntHandlerQueue_HandlerCallbackUserdata;

typedef enum {
    INT_HANDLER_CALLBACK_STOP_SEARCH,
    INT_HANDLER_CALLBACK_CONTINUE_SEARCH
} IntHandlerQueue_CallbackReturnCode;

/// IRQ handler. Returns FALSE if further handler execution should be stopped
typedef IntHandlerQueue_CallbackReturnCode(*IntHandlerQueue_HandlerCallback)(IntHandlerQueue_HandlerCallbackUserdata);

typedef enum {
    INT_HANDLER_SVC,
    INT_HANDLER_SYSTICK,
    INT_HANDLER_GPIO,
    INT_HANDLER_NVM,
    INT_HANDLER_UART,
    INT_HANDLER_SPI,
    INT_HANDLER_TIMER_1A,
    INT_HANDLER_TIMER_1B,
    INT_HANDLER_TIMER_2A,
    INT_HANDLER_TIMER_2B,
    INT_HANDLER_RTC,
    INT_HANDLER_WATCHDOG,
    INT_HANDLER_ADC,
    INT_HANDLER_I2C2,
    INT_HANDLER_I2C1,
    INT_HANDLER_DMA,
    INT_HANDLER_MAX
} IntHandlerQueue_SupportedIRQs;

#define INT_HANDLER_QUEUE_INVALID_HANDLER ((IntHandlerQueue_HandlerID)-1)

#ifndef INT_HANDLER_QUEUE_NUM_HANDLERS 
/// Number of handlers for each IRQ
#define INT_HANDLER_QUEUE_NUM_HANDLERS 4
#endif

#define INT_HANDLER_QUEUE_PRIO_RESERVED ((uint32_t)-1)

void IntHandlerQueue_Init();

BOOL IntHandlerQueue_IsInit();

/// DO NOT ADD/CHANGE HANDLERS DURING AN ISR

IntHandlerQueue_HandlerID IntHandlerQueue_AddHandler(
    IntHandlerQueue_SupportedIRQs           _irq_type, 
    uint32_t                                _prio, 
    IntHandlerQueue_HandlerCallback         _handler,
    IntHandlerQueue_HandlerCallbackUserdata _userdata);

BOOL IntHandlerQueue_RemoveHandler(IntHandlerQueue_SupportedIRQs _irq_type, IntHandlerQueue_HandlerID _handler_id);

BOOL IntHandlerQueue_ChangePrio(IntHandlerQueue_SupportedIRQs _irq_type, IntHandlerQueue_HandlerID _handler_id, uint32_t _new_prio);

#endif