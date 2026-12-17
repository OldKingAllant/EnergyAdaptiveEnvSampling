#ifndef STRING_FORMAT_H
#define STRING_FORMAT_H

#include <stdarg.h>
#include <stdint.h>

uint32_t FORMAT_SnPrintf(char* restrict _dst, uint32_t _dst_len, const char* restrict _fmt, ...);
uint32_t FORMAT_vSnPrintf(char* restrict _dst, uint32_t _dst_len, const char* restrict _fmt, va_list _args);

#endif