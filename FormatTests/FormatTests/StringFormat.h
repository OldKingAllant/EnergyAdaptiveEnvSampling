#ifndef STRING_FORMAT_H
#define STRING_FORMAT_H

#include <stdint.h>

typedef uint8_t BOOL;

#define TRUE 1
#define FALSE 0

uint32_t FORMAT_SnPrintf(char* __restrict _dst, uint32_t _dst_len, const char* __restrict _fmt, ...);

#endif