#include "IntHandlerQueue.h"
#include "CriticalSection.h"

#include "core_cmInstr.h"
#include "hal_types.h"
#include <stdint.h>

typedef struct _IntHandlerQueue_Handler {
    IntHandlerQueue_HandlerID               handler_id;
    uint32_t                                handler_prio;
    IntHandlerQueue_HandlerCallback         handler_callback;
    IntHandlerQueue_HandlerCallbackUserdata handler_userdata;
    struct _IntHandlerQueue_Handler*        handler_next;
} IntHandlerQueue_Handler;

typedef struct {
    IntHandlerQueue_Handler  slots[INT_HANDLER_QUEUE_NUM_HANDLERS];
    IntHandlerQueue_Handler* free_list;
    IntHandlerQueue_Handler* used_list;
} IntHandlerQueue_HandlerChain;

static IntHandlerQueue_HandlerChain g_handler_chains[INT_HANDLER_MAX];
static BOOL                      g_is_init = FALSE;
static IntHandlerQueue_HandlerID g_curr_handler_id;

void IntHandlerQueue_HandleInterrupt(IntHandlerQueue_SupportedIRQs _int_number) {
    if(!g_is_init) {
        return;
    }
    if(_int_number >= INT_HANDLER_MAX) {
        return;
    }
    // As long as all ISR do not modify the handler chain,
    // doing this without disabling interrupts is ok,
    // since no state is modified. Nested interrupts should work
    IntHandlerQueue_HandlerChain* chain = &g_handler_chains[_int_number];
    IntHandlerQueue_Handler* curr_handler = chain->used_list;
    while (NULL != curr_handler) {
        IntHandlerQueue_CallbackReturnCode should_continue = curr_handler->handler_callback(curr_handler->handler_userdata);
        if(INT_HANDLER_CALLBACK_STOP_SEARCH == should_continue) {
            break;
        }
        curr_handler = curr_handler->handler_next;
    }
}

void SVC_Handler(void) { IntHandlerQueue_HandleInterrupt(INT_HANDLER_SVC); }
void SysTick_Handler(void) { IntHandlerQueue_HandleInterrupt(INT_HANDLER_SYSTICK); }
void GPIO_Handler(void) { IntHandlerQueue_HandleInterrupt(INT_HANDLER_GPIO); }
void NVM_Handler(void) { IntHandlerQueue_HandleInterrupt(INT_HANDLER_NVM); }
void UART_Handler(void) { IntHandlerQueue_HandleInterrupt(INT_HANDLER_UART); }
void SPI_Handler(void) { IntHandlerQueue_HandleInterrupt(INT_HANDLER_SPI); }
//void MFT1A_Handler(void) { IntHandlerQueue_HandleInterrupt(INT_HANDLER_TIMER_1A); }
//void MFT1B_Handler(void) { IntHandlerQueue_HandleInterrupt(INT_HANDLER_TIMER_1B); }
//void MFT2A_Handler(void) { IntHandlerQueue_HandleInterrupt(INT_HANDLER_TIMER_2A); }
//void MFT2B_Handler(void) { IntHandlerQueue_HandleInterrupt(INT_HANDLER_TIMER_2B); }
void RTC_Handler(void) { IntHandlerQueue_HandleInterrupt(INT_HANDLER_RTC); }
//void WDG_Handler(void) { IntHandlerQueue_HandleInterrupt(INT_HANDLER_WATCHDOG); }
void ADC_Handler(void) { IntHandlerQueue_HandleInterrupt(INT_HANDLER_ADC); }
void I2C2_Handler(void) { IntHandlerQueue_HandleInterrupt(INT_HANDLER_I2C2); }
void I2C1_Handler(void) { IntHandlerQueue_HandleInterrupt(INT_HANDLER_I2C1); }
void DMA_Handler(void) { IntHandlerQueue_HandleInterrupt(INT_HANDLER_DMA); }

IntHandlerQueue_CallbackReturnCode IntHandlerQueue_DoNothingCallback(IntHandlerQueue_HandlerCallbackUserdata _) { return INT_HANDLER_CALLBACK_CONTINUE_SEARCH; }

void IntHandlerQueue_Init() {
    if(g_is_init) {
        return;
    }

    g_curr_handler_id = 0;

    for (uint32_t curr_chain = 0; curr_chain < INT_HANDLER_MAX; curr_chain++) {
        IntHandlerQueue_HandlerChain* chain = &g_handler_chains[curr_chain];

        chain->used_list = NULL;

        for(uint32_t curr_slot = 0; curr_slot < INT_HANDLER_QUEUE_NUM_HANDLERS; curr_slot++) {
            IntHandlerQueue_Handler* slot = &chain->slots[curr_slot];
            slot->handler_id = INT_HANDLER_QUEUE_INVALID_HANDLER;
            slot->handler_prio = INT_HANDLER_QUEUE_PRIO_RESERVED;
            slot->handler_callback = IntHandlerQueue_DoNothingCallback;
            slot->handler_userdata = NULL;

            if(curr_slot < INT_HANDLER_QUEUE_NUM_HANDLERS - 1) {
                slot->handler_next = &chain->slots[curr_slot + 1];
            } else {
                slot->handler_next = NULL;
            }
        }

        chain->free_list = &chain->slots[0];
    }

    // Mainly a hint to the compiler to NOT
    // move the g_is_init assignment above
    __DSB();

    g_is_init = TRUE;
}

BOOL IntHandlerQueue_IsInit() {
    return g_is_init;
}

///////////////////////////////////////////////////////////////////

/// To call in critical section

IntHandlerQueue_Handler* IntHandlerQueue_PopFreeSlot(IntHandlerQueue_SupportedIRQs _irq_type) {
    // Assume _irq_type is valid
    IntHandlerQueue_HandlerChain* chain = &g_handler_chains[_irq_type];
    if(NULL == chain->free_list) {
        return NULL;
    }

    IntHandlerQueue_Handler* slot = chain->free_list;
    chain->free_list = slot->handler_next;
    slot->handler_next = NULL;

    return slot;
}

void IntHandlerQueue_PushFreeSlot(IntHandlerQueue_SupportedIRQs _irq_type, IntHandlerQueue_Handler* _slot) {
    IntHandlerQueue_HandlerChain* chain = &g_handler_chains[_irq_type];
    if(NULL == chain->free_list) {
        chain->free_list = _slot;
        return;
    }

    IntHandlerQueue_Handler* prev_head = chain->free_list;
    chain->free_list = _slot;
    _slot->handler_next = prev_head;
}

void IntHandlerQueue_InsertUsedSlot(IntHandlerQueue_SupportedIRQs _irq_type, IntHandlerQueue_Handler* _slot) {
    IntHandlerQueue_HandlerChain* chain = &g_handler_chains[_irq_type];
    if(NULL == chain->used_list) {
        chain->used_list = _slot;
        return;
    }
    IntHandlerQueue_Handler* curr_slot = chain->used_list;
    IntHandlerQueue_Handler* prev_slot = curr_slot;

    while (NULL != curr_slot) {
        if(curr_slot->handler_prio < _slot->handler_prio) {
            break;
        }
        prev_slot = curr_slot;
        curr_slot = curr_slot->handler_next;
    }

    if(NULL == curr_slot) {
        // Insert at the end of the list
        prev_slot->handler_next = _slot;
        return;
    }

    if(chain->used_list == curr_slot) {
        IntHandlerQueue_Handler* old_head = chain->used_list;
        chain->used_list = _slot;
        _slot->handler_next = old_head;
    }

    prev_slot->handler_next = _slot;
    _slot->handler_next = curr_slot;
}

IntHandlerQueue_Handler* IntHandlerQueue_PopUsedSlot(IntHandlerQueue_SupportedIRQs _irq_type) {
    IntHandlerQueue_HandlerChain* chain = &g_handler_chains[_irq_type];
    if(NULL == chain->used_list) {
        return NULL;
    }

    IntHandlerQueue_Handler* slot = chain->used_list;
    chain->used_list = slot->handler_next;
    slot->handler_next = NULL;

    return slot;
}

BOOL IntHandlerQueue_ContainsID(IntHandlerQueue_SupportedIRQs _irq_type, IntHandlerQueue_HandlerID _id) {
    if(!g_is_init) {
        return FALSE;
    }

    IntHandlerQueue_HandlerChain* chain = &g_handler_chains[_irq_type];
    IntHandlerQueue_Handler* curr_slot = chain->used_list;

    while (NULL != curr_slot) {
        if(curr_slot->handler_id == _id) {
            return TRUE;
        }
        curr_slot = curr_slot->handler_next;
    }

    return FALSE;
}

///////////////////////////////////////////////////////////////////

IntHandlerQueue_HandlerID IntHandlerQueue_AddHandler(
    IntHandlerQueue_SupportedIRQs           _irq_type, 
    uint32_t                                _prio, 
    IntHandlerQueue_HandlerCallback         _handler,
    IntHandlerQueue_HandlerCallbackUserdata _userdata) {
    if(!g_is_init || _irq_type >= INT_HANDLER_MAX) {
        return INT_HANDLER_QUEUE_INVALID_HANDLER;
    }

    CRITICAL_SECTION_BEGIN();

    IntHandlerQueue_Handler* slot = IntHandlerQueue_PopFreeSlot(_irq_type);
    if(NULL == slot) {
        CRITICAL_SECTION_END();
        return INT_HANDLER_QUEUE_INVALID_HANDLER;
    }

    IntHandlerQueue_HandlerID id = g_curr_handler_id++;

    slot->handler_id = id;
    slot->handler_prio = _prio;
    slot->handler_callback = _handler;
    slot->handler_userdata = _userdata;

    IntHandlerQueue_InsertUsedSlot(_irq_type, slot);

    CRITICAL_SECTION_END();

    return id;
}

BOOL IntHandlerQueue_RemoveHandler(IntHandlerQueue_SupportedIRQs _irq_type, IntHandlerQueue_HandlerID _handler_id) {
    if(!g_is_init || _irq_type >= INT_HANDLER_MAX) {
        return FALSE;
    }

    CRITICAL_SECTION_BEGIN();

    // Cannot do ChangePrio in its own critical section, but must fuse both ChangePrio 
    // and Pop/Push in the same crit. section, otherwise an IRQ may happen
    // after moving the handler to the top of its queue, but before
    // removing it

    BOOL move_successfull = IntHandlerQueue_ChangePrio(_irq_type, _handler_id, INT_HANDLER_QUEUE_PRIO_RESERVED);
    if(!move_successfull) {
        CRITICAL_SECTION_END();
        return FALSE;
    }

    IntHandlerQueue_Handler* slot = IntHandlerQueue_PopUsedSlot(_irq_type);
    IntHandlerQueue_PushFreeSlot(_irq_type, slot);

    CRITICAL_SECTION_END();

    return TRUE;
}

BOOL IntHandlerQueue_ChangePrio(IntHandlerQueue_SupportedIRQs _irq_type, IntHandlerQueue_HandlerID _handler_id, uint32_t _new_prio) {
    if(!g_is_init || _irq_type >= INT_HANDLER_MAX) {
        return FALSE;
    }

    CRITICAL_SECTION_BEGIN();

    IntHandlerQueue_HandlerChain* chain = &g_handler_chains[_irq_type];

    IntHandlerQueue_Handler* curr_slot = chain->used_list;
    IntHandlerQueue_Handler* prev_slot = curr_slot;

    while (NULL != curr_slot) {
        if(curr_slot->handler_id == _handler_id) {
            break;
        }
        prev_slot = curr_slot;
        curr_slot = curr_slot->handler_next;
    }

    if(NULL == curr_slot) {
        CRITICAL_SECTION_END();
        return FALSE;
    }

    if(chain->used_list == curr_slot) {
        CRITICAL_SECTION_END();
        return TRUE;
    }

    prev_slot->handler_next = curr_slot->handler_next;
    curr_slot->handler_next = NULL;

    curr_slot->handler_prio = _new_prio;

    IntHandlerQueue_InsertUsedSlot(_irq_type, curr_slot);

    CRITICAL_SECTION_END();

    return FALSE;
}