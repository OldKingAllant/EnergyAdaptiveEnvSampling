#include "EvQueue.h"
#include "BlueNRG1.h"
#include "CriticalSection.h"
#include "Com.h"

#include "ble_status.h"
#include "core_cmFunc.h"
#include "core_cmInstr.h"
#include "hal_types.h"
#include "bluenrg1_stack.h"
#include "sleep.h"
#include "bluenrg1_api.h"

#include <stdint.h>

#define EV_QUEUE_VTIMER 0

/// The current implementation uses systick as step value
/// Timers should be used instead, but using the timers
/// along with the BLE stack requires a setup that I currently
/// don't want to do.

/// TODO: Maybe port to harwdare timers

typedef struct _EvQueue_Event {
    EvQueue_EventID               ev_id;          // Monotonic incrementing event ID. If it overflows, we may have a problem.
                                                  // Resetting to zero is not possible if there are active events, 
                                                  // since for each event we are giving its ID to the caller.
                                                  // But probably its fine to do nothing. I think it is extremely
                                                  // unlikely that it overflows in the first place and, if it did,
                                                  // that there's still one or more events with the same ids.
    uint32_t                      ev_expire_time; // Initial time set for the event to expire
    uint32_t                      ev_rem_time;    // Remaining steps before expire. We cannot use an absolute time here
                                                  // since it is much more likely than the ev. id to overflow,
                                                  // which would certainly cause problems
    uint32_t                      ev_priority;
    EvQueue_EventCallback         ev_callback;
    EvQueue_EventCallbackUserData ev_userdata;
    struct _EvQueue_Event*        ev_next;
} EvQueue_Event;

static EvQueue_Event   g_events[EV_QUEUE_NUM_EVENTS];
static EvQueue_EventID g_curr_ev_id;
static EvQueue_Event*  g_event_used_list;
static EvQueue_Event*  g_event_free_list;
static uint32_t        g_curr_step;
static BOOL            g_is_init;

static BOOL            g_inside_callback;
static EvQueue_Event*  g_curr_event;
static BOOL            g_event_reinserted;
static uint32_t        g_reinsert_prio;
static uint32_t        g_reinsert_expire_time;
static uint32_t        g_reinsert_id;

static uint32_t        g_last_timestamp;
static BOOL            g_is_timer_running;

uint32_t EvQueue_GetTimestamp() {
    return HAL_VTimerGetCurrentTime_sysT32();
}

void EvQueue_DoNothingCallback(EvQueue_EventCallbackUserData _) {
    //
}

void EvQueue_Init() {
    if(g_is_init) {
        return;
    }

    g_curr_step = 0;
    g_curr_ev_id = 0;
    g_event_used_list = NULL;
    g_event_free_list = &g_events[0];
    
    for(uint32_t curr_event = 0; curr_event < EV_QUEUE_NUM_EVENTS; curr_event++) {
        g_events[curr_event].ev_callback = EvQueue_DoNothingCallback;
        g_events[curr_event].ev_id = EV_QUEUE_INVALID_EVENT;
        
        if(curr_event < EV_QUEUE_NUM_EVENTS - 1) {
            g_events[curr_event].ev_next = &g_events[curr_event + 1];
        } else {
            g_events[curr_event].ev_next = NULL;
        }
    }

    g_inside_callback = FALSE;
    g_curr_event = NULL;
    g_event_reinserted = FALSE;
    g_reinsert_prio = 0;
    g_reinsert_expire_time = 0;

    g_is_timer_running = FALSE;
    g_last_timestamp = HAL_VTimerGetCurrentTime_sysT32();

    __DSB();

    g_is_init = TRUE;
}

BOOL EvQueue_IsInit() {
    return g_is_init;
}

///////////////////////////////////////////////////////////////////

/// Call following functions in a critical section

void EvQueue_SubtractElapsedTime() {
    uint32_t curr_timestamp = EvQueue_GetTimestamp();
    
    uint32_t _elapsed = 0;
    if(g_last_timestamp > curr_timestamp) {
        // Overflow
        // Accumulate remamining steps to overflow + the new counter value
        _elapsed = HAL_VTimerDiff_ms_sysT32((UINT32_MAX - g_last_timestamp) + 1 + curr_timestamp, 0);
    } else {
        _elapsed = HAL_VTimerDiff_ms_sysT32(curr_timestamp, g_last_timestamp);
    }
    EvQueue_Event* curr_event = g_event_used_list;
    while (NULL != curr_event) {
        if(curr_event->ev_rem_time < _elapsed) { // This should never happen
            curr_event->ev_rem_time = 0;
        } else {
            curr_event->ev_rem_time -= _elapsed;
        }
        
        curr_event = curr_event->ev_next;
    }
    g_last_timestamp = EvQueue_GetTimestamp();
}

EvQueue_Event* EvQueue_PopFreeSlot() {
    if(NULL == g_event_free_list) {
        return NULL;
    }

    EvQueue_Event* free_slot = g_event_free_list;
    g_event_free_list = free_slot->ev_next;
    free_slot->ev_next = NULL;

    return free_slot;
}

void EvQueue_PushFreeSlot(EvQueue_Event* _slot) {
    if(NULL == g_event_free_list) {
        g_event_free_list = _slot;
        return;
    }
    
    EvQueue_Event* old_head = g_event_free_list;
    g_event_free_list = _slot;
    g_event_free_list->ev_next = old_head;
}

/// Return true if _ev1 happens later than _ev2 or it has lower priority
BOOL EvQueue_EventComesAfter(EvQueue_Event* _ev1, EvQueue_Event* _ev2) {
    if(_ev1->ev_rem_time > _ev2->ev_rem_time) {
        return TRUE;
    }
    if(_ev1->ev_rem_time == _ev2->ev_rem_time &&
        _ev1->ev_priority < _ev2->ev_priority) {
            return TRUE;
    }
    return FALSE;
}

void EvQueue_InsertUsedSlot(EvQueue_Event* _slot) {
    EvQueue_Event* curr_slot = g_event_used_list;
    if(NULL == curr_slot) {
        g_event_used_list = _slot;
        return;
    }
    EvQueue_Event* prev_slot = curr_slot;
    while (NULL != curr_slot) {
        if(!EvQueue_EventComesAfter(_slot, curr_slot)) {
            break;
        }
        prev_slot = curr_slot;
        curr_slot = curr_slot->ev_next;
    }
    if(curr_slot == NULL) {
        // Event goes at the end of the list
        prev_slot->ev_next = _slot;
        return;
    }
    if(g_event_used_list == curr_slot) {
        // Put at list head
        EvQueue_Event* old_head = g_event_used_list;
        g_event_used_list = _slot;
        g_event_used_list->ev_next = old_head;
        return;
    }
    prev_slot->ev_next = _slot;
    _slot->ev_next = curr_slot;
}

EvQueue_Event* EvQueue_PopUsedSlot() {
    if(NULL == g_event_used_list) {
        return NULL;
    }

    EvQueue_Event* used_slot = g_event_used_list;
    g_event_used_list = used_slot->ev_next;
    used_slot->ev_next = NULL;

    return used_slot;
}

BOOL EvQueue_ContainsID(EvQueue_EventID _ev_id) {
    if(NULL == g_event_used_list) {
        return FALSE;
    }

    EvQueue_Event* curr_slot = g_event_used_list;
    while (NULL != curr_slot) {
        if(curr_slot->ev_id == _ev_id) {
            return TRUE;
        }
        curr_slot = curr_slot->ev_next;
    }

    return FALSE;
}

void EvQueue_StartTimer(uint32_t _elapsed) {
    if(g_is_timer_running) {
        return;
    }
    if(BLE_STATUS_SUCCESS != HAL_VTimerStart_ms(EV_QUEUE_VTIMER, (int32_t)_elapsed)) {
        while (TRUE) {}
    }
    g_is_timer_running = TRUE;
}

void EvQueue_StopTimer() {
    if(!g_is_timer_running) {
        return;
    }
    HAL_VTimer_Stop(EV_QUEUE_VTIMER);
    g_is_timer_running = FALSE;
}

void EvQueue_RescheduleTimer() {
    CRITICAL_SECTION_BEGIN();
    EvQueue_StopTimer();
    if(NULL != g_event_used_list) {
        EvQueue_SubtractElapsedTime();
        CRITICAL_SECTION_END();
        EvQueue_StartTimer(g_event_used_list->ev_rem_time);
    }
    CRITICAL_SECTION_END();
}

///////////////////////////////////////////////////////////////////

#include "Com.h"

void EvQueue_Step() {
    if(!g_is_init) {
        return;
    }

    CRITICAL_SECTION_BEGIN();

    EvQueue_SubtractElapsedTime();

    while (TRUE) {
        if(NULL == g_event_used_list) {
            break;
        }
        EvQueue_Event* top = g_event_used_list;

        if(0 == top->ev_rem_time) {
            g_event_reinserted = FALSE;
            g_curr_event = EvQueue_PopUsedSlot();
            g_inside_callback = TRUE;
            g_curr_event->ev_callback(g_curr_event->ev_userdata);
            g_inside_callback = FALSE;
            if(g_event_reinserted) {
                g_event_reinserted = FALSE;
                g_curr_event->ev_id = g_reinsert_id;
                g_curr_event->ev_expire_time = g_curr_event->ev_rem_time = g_reinsert_expire_time;
                g_curr_event->ev_priority = g_reinsert_prio;
                EvQueue_InsertUsedSlot(g_curr_event);
            } else {
                EvQueue_PushFreeSlot(g_curr_event);
            }
        } else {
            break;
        }
    }

    if(NULL != g_event_used_list) {
        EvQueue_StartTimer(g_event_used_list->ev_rem_time);
    }

    CRITICAL_SECTION_END();
}

EvQueue_EventID EvQueue_InsertEvent(uint32_t _elapsed_time, uint32_t _priority, EvQueue_EventCallback _callback, EvQueue_EventCallbackUserData _userdata) {
    if(!g_is_init) {
        return EV_QUEUE_INVALID_EVENT;
    }

    EvQueue_RescheduleTimer();

    CRITICAL_SECTION_BEGIN();

    EvQueue_Event* slot = EvQueue_PopFreeSlot();
    if(NULL == slot) {
        CRITICAL_SECTION_END();
        return EV_QUEUE_INVALID_EVENT;
    }

    EvQueue_EventID new_id = g_curr_ev_id++;

    slot->ev_id = new_id;
    slot->ev_expire_time = slot->ev_rem_time = _elapsed_time;
    slot->ev_priority = _priority;
    slot->ev_callback = _callback;
    slot->ev_userdata = _userdata;
    EvQueue_InsertUsedSlot(slot);

    CRITICAL_SECTION_END();

    // Assume that HAL_VTimerStart_* use their own critical
    // section, which does not take into account which
    // interrupts we are using. If the virtual timer
    // uses a hw timer as backend, it won't work
    EvQueue_RescheduleTimer();

    // HAL_VTimerStart_* only inserts the expire time
    // in a list, it does not actually start the 
    // hw timer. Force timer start
    BTLE_StackTick();

    return new_id;
}

EvQueue_EventID EvQueue_ReInsertEvent(uint32_t _elapsed_time, uint32_t _priority) {
    if(!g_is_init || !g_inside_callback) {
        return EV_QUEUE_INVALID_EVENT;
    }

    g_reinsert_prio = _priority;
    g_reinsert_expire_time = _elapsed_time;
    g_event_reinserted = TRUE;
    g_reinsert_id = g_curr_ev_id + 1;

    // No need to reschedule, already done by
    // EvQueue_Step

    return g_reinsert_id;
}

BOOL EvQueue_RemoveEvent(EvQueue_EventID _ev_id) {
    if(!EvQueue_IsInit()) {
        return FALSE;
    }

    CRITICAL_SECTION_BEGIN();

    if(g_inside_callback && g_curr_event->ev_id == _ev_id) {
        CRITICAL_SECTION_END();
        return FALSE;
    }

    EvQueue_Event* curr_slot = g_event_used_list;
    EvQueue_Event* prev_slot = curr_slot;

    while (NULL != curr_slot) {
        if(curr_slot->ev_id == _ev_id) {
            break;
        }
        prev_slot = curr_slot;
        curr_slot = curr_slot->ev_next;
    }

    if(NULL == curr_slot) {
        CRITICAL_SECTION_END();
        return FALSE;
    }

    if(curr_slot == g_event_used_list) {
        g_event_used_list = curr_slot->ev_next;
    }

    prev_slot->ev_next = curr_slot->ev_next;
    curr_slot->ev_next = NULL;

    EvQueue_PushFreeSlot(curr_slot);

    CRITICAL_SECTION_END();

    EvQueue_RescheduleTimer();

    // HAL_VTimerStart_* only inserts the expire time
    // in a list, it does not actually start the 
    // hw timer. Force timer start
    BTLE_StackTick();
    
    return TRUE;
}

EvQueue_WaitResult EvQueue_WaitEvent(EvQueue_EventID _ev_id, EvQueue_WaitMode _wait_mode) {
    if(!g_is_init) {
        return EV_QUEUE_NOT_INIT;
    }

    if(EV_QUEUE_WAIT_HALT != _wait_mode && EV_QUEUE_WAIT_SLEEP != _wait_mode) {
        return EV_QUEUE_INVALID_MODE;
    }

    CRITICAL_SECTION_BEGIN();
    BOOL has_event = EvQueue_ContainsID(_ev_id);
    CRITICAL_SECTION_END();

    if(!has_event) {
        return EV_QUEUE_ID_NOT_FOUND;
    }

    while (has_event) {
        // Better follow the original structure
        // of the app. loop shown in the docs:
        // - Stack tick
        // - "App" tick
        // - Sleep
        // Otherwise the sleep might just
        // block indefinitely
        BTLE_StackTick();

        // Someone woke us up, 
        // verify if the event has been
        // removed
        CRITICAL_SECTION_BEGIN();
        has_event = EvQueue_ContainsID(_ev_id);
        CRITICAL_SECTION_END();

        if(!has_event) {
            break;
        }
        
        if(EV_QUEUE_WAIT_HALT == _wait_mode) {
            BlueNRG_Sleep(SLEEPMODE_CPU_HALT, 0, 0);
        }
        else if(EV_QUEUE_WAIT_SLEEP == _wait_mode) {
            BlueNRG_Sleep(SLEEPMODE_WAKETIMER, 0, 0);
        }
    }
    
    return EV_QUEUE_SUCCESS;
}

EvQueue_WaitResult EvQueue_WaitEventOrTimeout(EvQueue_EventID _ev_id, uint32_t _timeout, EvQueue_WaitMode _wait_mode) {
    if(!g_is_init) {
        return EV_QUEUE_NOT_INIT;
    }

    if(EV_QUEUE_WAIT_HALT != _wait_mode && EV_QUEUE_WAIT_SLEEP != _wait_mode) {
        return EV_QUEUE_INVALID_MODE;
    }

    CRITICAL_SECTION_BEGIN();
    BOOL has_event = EvQueue_ContainsID(_ev_id);

    if(!has_event) {
        CRITICAL_SECTION_END();
        return EV_QUEUE_ID_NOT_FOUND;
    }

    /// Keep this insert inside the critical section, so that no one is able
    /// to insert another event in the meantime
    EvQueue_EventID dummy_id = EvQueue_InsertEvent(_timeout + 1, 0, EvQueue_DoNothingCallback, NULL);

    if(EV_QUEUE_INVALID_EVENT == dummy_id) {
        CRITICAL_SECTION_END();
        return EV_QUEUE_FULL;
    }

    BOOL has_dummy_id = TRUE;

    CRITICAL_SECTION_END();

    while (has_event && has_dummy_id) {
        BTLE_StackTick();

        // Someone woke us up, 
        // verify if the event has been
        // removed
        CRITICAL_SECTION_BEGIN();
        has_event = EvQueue_ContainsID(_ev_id);
        has_dummy_id = EvQueue_ContainsID(dummy_id);
        CRITICAL_SECTION_END();

        if(!has_event || !has_dummy_id) {
            break;
        }

        if(EV_QUEUE_WAIT_HALT == _wait_mode) {
            BlueNRG_Sleep(SLEEPMODE_CPU_HALT, 0, 0);
        }
        else if(EV_QUEUE_WAIT_SLEEP == _wait_mode) {
            BlueNRG_Sleep(SLEEPMODE_WAKETIMER, 0, 0);
        }
    }

    if(has_event && !has_dummy_id) {
        return EV_QUEUE_TIMEOUT;
    }

    if(has_dummy_id) {
        /// The event may expire in between the
        /// last critical section and here,
        /// but that is not a problem
        EvQueue_RemoveEvent(dummy_id);
    }

    return EV_QUEUE_SUCCESS;
}

EvQueue_WaitResult EvQueue_WaitNextEvent(EvQueue_WaitMode _wait_mode) {
    if(!g_is_init) {
        return EV_QUEUE_NOT_INIT;
    }

    if(EV_QUEUE_WAIT_HALT != _wait_mode && EV_QUEUE_WAIT_SLEEP != _wait_mode) {
        return EV_QUEUE_INVALID_MODE;
    }

    CRITICAL_SECTION_BEGIN();
    if(NULL == g_event_used_list) {
        CRITICAL_SECTION_END();
        return EV_QUEUE_ID_NOT_FOUND;
    }
    EvQueue_EventID first_event = g_event_used_list->ev_id;
    CRITICAL_SECTION_END();

    while (TRUE) {
        BTLE_StackTick();

        CRITICAL_SECTION_BEGIN();
        if(!EvQueue_ContainsID(first_event)) { // Event probably expired, we can return
            break;
        }
        // The are still some events in the list, for sure
        // Otherwise the previous check would have exited the loop
        // Make sure that we are waiting for the event at the top
        first_event = g_event_used_list->ev_id;
        CRITICAL_SECTION_END();

        if(EV_QUEUE_WAIT_HALT == _wait_mode) {
            BlueNRG_Sleep(SLEEPMODE_CPU_HALT, 0, 0);
        }
        else if(EV_QUEUE_WAIT_SLEEP == _wait_mode) {
            BlueNRG_Sleep(SLEEPMODE_WAKETIMER, 0, 0);
        }
    }

    CRITICAL_SECTION_END();

    return EV_QUEUE_SUCCESS;
}

void HAL_VTimerTimeoutCallback(uint8_t _timerNum) {
    if(EV_QUEUE_VTIMER == _timerNum) {
        g_is_timer_running = FALSE;
        EvQueue_Step();
    }
}

SleepModes App_SleepMode_Check(SleepModes _sleepMode) {
    if(!COM_IsSendIdle()) {
        return SLEEPMODE_CPU_HALT;
    }
    return _sleepMode;
}