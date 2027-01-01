#ifndef EV_QUEUE
#define EV_QUEUE

#include "hal_types.h"
#include <stdint.h>
#include <stddef.h>

/// Library for simple event queue. Needs system tick 
/// interrupt to work. Events have 1 ms resolution max.
/// Events are oneshot, unless manually rescheduled

/// Define before including this file to change the number of allowed events
#ifndef EV_QUEUE_NUM_EVENTS
    #define EV_QUEUE_NUM_EVENTS 16
#endif

#define EV_QUEUE_INVALID_EVENT ((uint64_t)-1)

typedef void* EvQueue_EventCallbackUserData;
typedef void(*EvQueue_EventCallback)(EvQueue_EventCallbackUserData);

typedef uint64_t EvQueue_EventID;

void EvQueue_Init();

BOOL EvQueue_IsInit();

void EvQueue_Step();

EvQueue_EventID EvQueue_InsertEvent(uint32_t _elapsed_time, uint32_t _priority, EvQueue_EventCallback _callback, EvQueue_EventCallbackUserData _userdata);

/// Call this from inside an event callback to reuse its slot and parameters
EvQueue_EventID EvQueue_ReInsertEvent(uint32_t _elapsed_time, uint32_t _priority);

BOOL EvQueue_RemoveEvent(EvQueue_EventID _ev_id);

typedef enum {
    EV_QUEUE_SUCCESS,
    EV_QUEUE_NOT_INIT,
    EV_QUEUE_ID_NOT_FOUND,
    EV_QUEUE_TIMEOUT,
    EV_QUEUE_FULL, /// Waiting for event or timeout requires 
                  /// inserting a dummy event which works
                  /// as fallback for the other event.
                  /// If no space is found, we cannot insert
    /// Invalid wait mode
    EV_QUEUE_INVALID_MODE
} EvQueue_WaitResult;

typedef enum {
    EV_QUEUE_WAIT_HALT,
    EV_QUEUE_WAIT_SLEEP
} EvQueue_WaitMode;

EvQueue_WaitResult EvQueue_WaitEvent(EvQueue_EventID _ev_id, EvQueue_WaitMode _wait_mode);

EvQueue_WaitResult EvQueue_WaitEventOrTimeout(EvQueue_EventID _ev_id, uint32_t _timeout, EvQueue_WaitMode _wait_mode);

/// Use this if you have nothing to do. New events may be inserted
/// before this call finishes and they may be placed in the queue before
/// the event which was at the top when this function was called.
/// In such cases, the function will wait for the first event that completes
EvQueue_WaitResult EvQueue_WaitNextEvent(EvQueue_WaitMode _wait_mode);

/// Use this for signal-only events
void EvQueue_DoNothingCallback(EvQueue_EventCallbackUserData _);

uint32_t EvQueue_GetTimestamp();

#endif