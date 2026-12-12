#ifndef STACK_PROTECTION_H
#define STACK_PROTECTION_H

#include <stdint.h>

typedef void* StackProtector_StackCheckGuard;

typedef __attribute__((noreturn)) void(*StackProtector_StackChkFailCallback)();

void StackProtector_InitChkGuard();

void StackProtector_SetChkFailCallback(StackProtector_StackChkFailCallback _callback);

StackProtector_StackCheckGuard StackProtector_GetStackChkGuard();

/// Fill the stack from the function's position to 
/// the end with _value. Useful to determine
/// max stack usage
void StackProtector_FillStackDefaultValue(uint8_t _value);

#endif