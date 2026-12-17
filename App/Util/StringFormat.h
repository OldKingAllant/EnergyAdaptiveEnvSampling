#ifndef STRING_FORMAT_H
#define STRING_FORMAT_H

#include <stdint.h>

uint32_t FORMAT_SnPrintf(char* restrict _dst, uint32_t _dst_len, const char* restrict _fmt, ...);

#endif