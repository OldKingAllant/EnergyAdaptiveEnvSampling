#include "StringFormat.h"
#include "Assert.h"

#include "bluenrg_x_device.h"

#include <stdarg.h>
#include <stdint.h>
#include <ctype.h>
#include <string.h>
#include <stdlib.h>

#define FORMAT_PADDING_FIT ((uint32_t)-1)
#define FORMAT_TRUNCATE_FIT ((uint32_t)-1)

typedef enum {
    FORMAT_TYPE_STRING = 0,
    FORMAT_TYPE_CHAR = 1,
    FORMAT_TYPE_DEC = 2,
    FORMAT_TYPE_HEX = 4,
    FORMAT_TYPE_BIN = 8,
    FORMAT_TYPE_OCT = 16,
    FORMAT_TYPE_MOD_LONG_LONG = 128,
    FORMAT_TYPE_MOD_UPPERCASE = 256,
    FORMAT_TYPE_UNKNOWN
} FORMAT_Type;

typedef struct {
    FORMAT_Type type;
    BOOL         _unsigned;
    int32_t      padding;
    BOOL         variable_padding;
    BOOL         show_base;
    BOOL         show_plus;
    uint32_t     truncate;
    BOOL         variable_truncate;
} FORMAT_ParamFormat;

uint32_t FORMAT_NibbleToInt(char _nibble) {
    _nibble = toupper((int32_t)_nibble);
    return (_nibble >= '0' && _nibble <= '9') ? (uint32_t)(_nibble - '0') : 0xA + (uint32_t)(_nibble - 'A');
}

/// Parse up to _len bytes from *_str as hex. *_str is incremented
/// to the end of the number
const char* restrict FORMAT_StrnToIntHex(const char* restrict _str, uint32_t _len, uint32_t* _num) {
    *_num = 0;
    while ('\0' != *_str && 0 < _len) {
        if(!isxdigit((int32_t)(*_str))) {
            break;
        }
        *_num <<= 4; // Move one nibble to the left
        *_num |= FORMAT_NibbleToInt(*_str) & 0xF;
        _str++;
        _len--;
    }
    return _str;
}

const char* restrict FORMAT_StrnToInt(const char* restrict _str, uint32_t _len, uint32_t* _num, BOOL* _success) {
    *_num = 0;
    while ('\0' != *_str && 0 < _len) {
        if(!isdigit((int32_t)(*_str))) {
            break;
        }
        *_num *= 10;
        *_num += (*_str) - '0';
        _str++;
        _len--;
        *_success = TRUE;
    }
    return _str;
}

/*
\a	07	Alert (Beep, Bell) (added in C89)[1]
\b	08	Backspace
\enote 1	1B	Escape character
\f	0C	Formfeed Page Break
\n	0A	Newline (Line Feed); see below
\r	0D	Carriage Return
\t	09	Horizontal Tab
\v	0B	Vertical Tab
\\	5C	Backslash
\'	27	Apostrophe or single quotation mark
\"	22	Double quotation mark
\?	3F	Question mark (used to avoid trigraphs)
\nnnnote 2	nnn (octal)	The byte whose numerical value is given by nnn interpreted as an octal number
\xhh…	hh…	The byte whose numerical value is given by hh… interpreted as a hexadecimal number
\uhhhhnote 3	non-ASCII	Unicode code point below 10000 hexadecimal (added in C99)[1]: 26 
\Uhhhhhhhhnote 4	non-ASCII	Unicode code point where h is a hexadecimal digit
*/

/// Given pointer after \ returns its
/// escaped counterpart. Returns the
/// char itself if it is not recognized
const char* restrict FORMAT_GetEscapedChar(const char* restrict _str, char* _ch) {
    const char ch = *_str;
    _str++; // Move pointer after the escaped char

    switch (ch) {
    case 'a':
        *_ch = '\a';
        return _str;
    case 'b':
        *_ch = '\b';
        return _str;
    case 'f':
        *_ch = '\f';
        return _str;
    case 'n':
        *_ch = '\n';
        return _str;
    case 'r':
        *_ch = '\r';
        return _str;
    case 't':
        *_ch = '\t';
        return _str;
    case 'v':
        *_ch = '\v';
        return _str;
    case '\\':
        *_ch = '\\';
        return _str;
    case '\'':
        *_ch = '\'';
        return _str;
    case '\"':
        *_ch = '\"';
        return _str;
    case '?':
        *_ch = '\?';
        return _str;
    case '0':
        *_ch = '\0';
        return _str;
    case 'x': {
        uint32_t decoded = 0;
        _str = FORMAT_StrnToIntHex(_str, 2, &decoded); // Escaped char as hex number, max 1 byte
        *_ch = (char)decoded;
        return _str;
    }
    default:
        *_ch = ch;
        return _str;
    }
}

const char* restrict FORMAT_GetFormatType(const char* restrict _fmt, BOOL* _success, FORMAT_Type* _type, BOOL* _show_sign, BOOL* _unsigned) {
    const char* restrict orig_ptr = _fmt;

    *_success = FALSE;

    BOOL show_sign_temp = FALSE;
    if('+' == *_fmt) {
        show_sign_temp = TRUE;
        _fmt++;
    }

    if('\0' == *_fmt) {
        *_type = FORMAT_TYPE_UNKNOWN;
        return orig_ptr;
    }

    BOOL unsigned_temp = FALSE;
    if('u' == *_fmt) {
        unsigned_temp = TRUE;
        _fmt++;
    }

    BOOL has_ll_mod = FALSE;

    if('\0' == *_fmt) { // Format can simply be %[+]u
        *_type = FORMAT_TYPE_DEC;
        goto FORMAT_OK;
    }

    switch (*_fmt) {
    case 'l': {
        _fmt++;
        if('\0' == *_fmt) { // Allow %[+][u]l
            *_type = FORMAT_TYPE_DEC;
            goto FORMAT_OK;
        }
        if('l' == *_fmt) {
            has_ll_mod = TRUE;
            _fmt++;
        }
        if('\0' == *_fmt) { // Allow %[+][u]ll
            *_type = FORMAT_TYPE_DEC;
            goto FORMAT_OK;
        }
        switch (*_fmt) {
        case 'x':
            *_type = FORMAT_TYPE_HEX;
            break;
        case 'X':
            *_type = (FORMAT_Type)( FORMAT_TYPE_HEX | FORMAT_TYPE_MOD_UPPERCASE );
            break;
        case 'o':
            *_type = FORMAT_TYPE_OCT;
            break;
        case 'b':
            *_type = FORMAT_TYPE_BIN;
            break;
        case 's':
        case 'c':
            *_type = FORMAT_TYPE_UNKNOWN;
            return orig_ptr;
        case 'd': // Consider %ull %ll %ul ... as long/long long decimal
            *_type = FORMAT_TYPE_DEC;
            break;
        default: 
            *_type = FORMAT_TYPE_DEC;
            _fmt--; // Do not consume char
            break;
        }
    }   break;
    case 's':
        *_type = FORMAT_TYPE_STRING;
        break;
    case 'c':
        *_type = FORMAT_TYPE_CHAR;
        break;
    case 'x':
        *_type = FORMAT_TYPE_HEX;
        break;
    case 'X':
        *_type = (FORMAT_Type)( FORMAT_TYPE_HEX | FORMAT_TYPE_MOD_UPPERCASE );
        break;
    case 'o':
        *_type = FORMAT_TYPE_OCT;
        break;
    case 'b':
        *_type = FORMAT_TYPE_BIN;
        break;
    case 'd':
        *_type = FORMAT_TYPE_DEC;
        break;
    default:
        if (unsigned_temp) {
            *_type = FORMAT_TYPE_DEC;
            _fmt--;
        }
        break;
    }

    if (FORMAT_TYPE_UNKNOWN == *_type) {
        return orig_ptr;
    }

    _fmt++;

    if(FORMAT_TYPE_STRING == *_type || FORMAT_TYPE_CHAR == *_type) {
        if(show_sign_temp || unsigned_temp || has_ll_mod) {
            *_type = FORMAT_TYPE_UNKNOWN;
            return orig_ptr;
        }
    }

FORMAT_OK: // Yes, GOTOs are bad, yada yada
    if(has_ll_mod) {
        *_type = (FORMAT_Type)( *_type | FORMAT_TYPE_MOD_LONG_LONG );
    }

    *_show_sign = show_sign_temp;
    *_unsigned = unsigned_temp;

    *_success = TRUE;
    return _fmt;
}

#define FORMAT_TRUNCATE_MAX_DIGITS 2 // [0, 99]

const char* restrict FORMAT_GetTruncate(const char* restrict _fmt, BOOL* _success, uint32_t* _truncate, BOOL* _var_truncate) {
    if('.' != *_fmt) {
        *_success = FALSE;
        return _fmt;
    }

    const char* restrict orig_fmt = _fmt;

    _fmt++;
    if('\0' == *_fmt) {
        *_success = FALSE;
        return orig_fmt;
    }

    if('*' == *_fmt) {
        *_success = TRUE;
        *_var_truncate = TRUE;
        *_truncate = FORMAT_TRUNCATE_FIT;
        _fmt++;
        return _fmt;
    }

    uint32_t truncate_temp = 0;
    BOOL success_temp = FALSE;
    _fmt = FORMAT_StrnToInt(_fmt, FORMAT_TRUNCATE_MAX_DIGITS, &truncate_temp, &success_temp);

    if(!success_temp) {
        *_success = FALSE;
        return orig_fmt;
    }

    *_success = TRUE;
    *_truncate = truncate_temp;
    *_var_truncate = FALSE;

    return _fmt;
}

#define FORMAT_PADDING_MAX_DIGITS 2

const char* restrict FORMAT_GetPadding(const char* restrict _fmt, BOOL* _success, int32_t* _padding, BOOL* _var_padding) {
    if('.' == *_fmt) {
        *_success = FALSE;
        return _fmt;
    }

    if('*' == *_fmt) {
        *_success = TRUE;
        *_padding = FORMAT_PADDING_FIT;
        *_var_padding = TRUE;
        _fmt++;
        return _fmt;
    }

    const char* restrict orig_fmt = _fmt;

    if('\0' == *_fmt) {
        *_success = FALSE;
        return orig_fmt;
    }

    BOOL is_negative = FALSE;
    if('+' == *_fmt) {
        _fmt++;
    }
    else if('-' == *_fmt) {
        is_negative = TRUE;
        _fmt++;
    }

    if('\0' == *_fmt) {
        *_success = FALSE;
        return orig_fmt;
    }

    uint32_t padding_temp = 0;
    BOOL success_temp = FALSE;
    _fmt = FORMAT_StrnToInt(_fmt, FORMAT_PADDING_MAX_DIGITS, &padding_temp, &success_temp);

    if(!success_temp) {
        *_success = FALSE;
        return orig_fmt;
    }

    *_success = TRUE;
    if(is_negative) {
        *_padding = -(int32_t)padding_temp;
    } else {
        *_padding = (int32_t)padding_temp;
    }
    *_var_padding = FALSE;

    return _fmt;
}

const char* restrict FORMAT_GetParamFormat(const char* restrict _fmt, FORMAT_ParamFormat* _param_fmt, BOOL* _success) {
    // Parse format for a single parameter following a % (assume following char is not another %)
    // Expected [#][[[+|-]padding]|*][.truncate|*][+][u]type
    const char* restrict orig_ptr = _fmt;

    typedef enum {
        MAYBE_PADDING,
        MAYBE_TRUNCATE,
        TYPE,
        END
    } State;

    State curr_state = MAYBE_PADDING;

    _param_fmt->variable_padding = FALSE;
    _param_fmt->variable_truncate = FALSE;
    _param_fmt->_unsigned = FALSE;

    _param_fmt->show_base = FALSE;
    if('#' == *_fmt) {
        _param_fmt->show_base = TRUE;
        _fmt++;
    }
    _param_fmt->type = FORMAT_TYPE_UNKNOWN;
    _param_fmt->padding = FORMAT_PADDING_FIT;
    _param_fmt->truncate = FORMAT_TRUNCATE_FIT;    
    _param_fmt->show_plus = FALSE;

    BOOL has_padding = FALSE, has_truncate = FALSE;

    while ('\0' != *_fmt && END != curr_state) {
        switch (curr_state) {
        case MAYBE_PADDING : {
            BOOL success = FALSE;
            // First, try to parse type, if it succeeds, just return
            _fmt = FORMAT_GetFormatType(_fmt, &success, &_param_fmt->type, &_param_fmt->show_plus, &_param_fmt->_unsigned);
            if (success) {
                *_success = TRUE;
                return _fmt;
            }

            _fmt = FORMAT_GetPadding(_fmt, &has_padding, &_param_fmt->padding, &_param_fmt->variable_padding);
            curr_state = MAYBE_TRUNCATE;
        } break;
        case MAYBE_TRUNCATE : {
            BOOL success = FALSE;
            // First, try to parse type, if it succeeds, just return
            _fmt = FORMAT_GetFormatType(_fmt, &success, &_param_fmt->type, &_param_fmt->show_plus, &_param_fmt->_unsigned);
            if (success) {
                *_success = TRUE;
                return _fmt;
            }

            _fmt = FORMAT_GetTruncate(_fmt, &has_truncate, &_param_fmt->truncate, &_param_fmt->variable_truncate);
            curr_state = TYPE;
        } break;
        case TYPE: {
            // Last chance, only the format type is allowed now
            BOOL success = FALSE;
            _fmt = FORMAT_GetFormatType(_fmt, &success, &_param_fmt->type, &_param_fmt->show_plus, &_param_fmt->_unsigned);
            if(!success || _fmt == orig_ptr) {
                return orig_ptr;
            }
            curr_state = END;
        } break;
        case END:
            break;
        }
    }

    *_success = TRUE;
    return _fmt;
}

#define FORMAT_TEMP_BUF_SIZE 256

char g_temp_buf[FORMAT_TEMP_BUF_SIZE];

void FORMAT_CopyStr(const char* _src, uint32_t* _truncate) {
    if(FORMAT_TRUNCATE_FIT == *_truncate) {
        *_truncate = strnlen(_src, FORMAT_TEMP_BUF_SIZE);
    } else if(*_truncate >= FORMAT_TEMP_BUF_SIZE) {
        *_truncate = FORMAT_TEMP_BUF_SIZE;
    }
    uint32_t curr_len = 0;
    while ('\0' != *_src && curr_len < *_truncate) {
        g_temp_buf[curr_len++] = *_src++;
    }
    while (curr_len < *_truncate) {
        g_temp_buf[curr_len++] = ' ';
    }
}

uint32_t FORMAT_GetNumDigits(uint64_t _num, uint32_t _base) {
    if(0 == _base) {
        return ((uint32_t)-1);
    }
    if(0 == _num) {
        return 1;
    }
    uint32_t num_digits = 0;
    while (_num) {
        _num /= _base;
        num_digits++;
    }
    return num_digits;
}

void FORMAT_WriteNumberSigned(int64_t _num, uint32_t* _truncate) {
    uint32_t num_digits = FORMAT_GetNumDigits((uint64_t)llabs(_num), 10);
    if (FORMAT_TRUNCATE_FIT == *_truncate) {
        *_truncate = num_digits + (_num < 0 ? 1 : 0);
    }
    else if (*_truncate >= FORMAT_TEMP_BUF_SIZE) {
        *_truncate = FORMAT_TEMP_BUF_SIZE;
    }

    uint32_t curr_len = 0;
    if (*_truncate > num_digits) {
        uint32_t fill_len = (*_truncate - num_digits);
        if (_num < 0) {
            fill_len--;
        }
        while (fill_len--) {
            g_temp_buf[curr_len++] = '0';
        }
    }
    else {
        // Remove least significant digits (LSD lol)
        while (*_truncate < num_digits) {
            _num /= 10;
            num_digits--;
        }
    }

    if (_num < 0 && curr_len < *_truncate) {
        g_temp_buf[curr_len++] = '-';
    }

    // This is okay, LSDs have already been dropped,
    // so we have enough space to write
    uint32_t write_pos = *_truncate - 1;
    uint64_t num_u = (uint64_t)llabs(_num);
    while (curr_len <= write_pos && (int32_t)write_pos >= 0) {
        uint32_t digit = (uint32_t)(num_u % 10);
        num_u /= 10;
        char ch = digit + '0';
        g_temp_buf[write_pos] = ch;
        write_pos--;
    }
}

void FORMAT_WriteNumber(uint64_t _num, uint32_t* _truncate, uint32_t _base, BOOL _uppercase) {
    if(0 == _base || _base > 16) {
        return;
    }
    uint32_t num_digits = FORMAT_GetNumDigits(_num, _base);
    if(FORMAT_TRUNCATE_FIT == *_truncate) {
        *_truncate = num_digits;
    } else if(*_truncate >= FORMAT_TEMP_BUF_SIZE) {
        *_truncate = FORMAT_TEMP_BUF_SIZE;
    }

    uint32_t curr_len = 0;
    if(*_truncate > num_digits) {
        uint32_t fill_len = (*_truncate - num_digits);
        while (fill_len--) {
            g_temp_buf[curr_len++] = '0';
        }
    } else {
        // Remove least significant digits (LSD lol)
        while (*_truncate < num_digits) {
            _num /= _base;
            num_digits--;
        }
    }
    
    // This is okay, LSDs have already been dropped,
    // so we have enough space to write
    char hex_base_ch = _uppercase ? 'A' : 'a';
    uint32_t write_pos = *_truncate - 1;
    while (curr_len <= write_pos && (int32_t)write_pos >= 0) {
        uint32_t digit = (uint32_t)(_num % _base);
        _num /= _base;
        char ch;
        if(digit >= 0 && digit <= 9) {
            ch = digit + '0';
        }
        else {
            ch = (digit - 0xA) + hex_base_ch;
        }
        g_temp_buf[write_pos] = ch;
        write_pos--;
    }
}

uint32_t FORMAT_vSnPrintf(char* restrict _dst, uint32_t _dst_len, const char* restrict _fmt, va_list _args) {
    va_list args;
    va_copy(args, _args);

    uint32_t curr_write_pos = 0;

    while (curr_write_pos < _dst_len && '\0' != *_fmt) {
        if(*_fmt != '%' && *_fmt != '\\') {
            _dst[curr_write_pos++] = *_fmt++;
            continue;
        }
        else {
            if('\\' == *_fmt) {
                ++_fmt;
                if ('\0' == *_fmt) {
                    assert_fail();
                }
                _fmt = FORMAT_GetEscapedChar(_fmt, &_dst[curr_write_pos++]);
            }
            else {
                ++_fmt;
                if('\0' == *_fmt) {
                    assert_fail();
                }
                if('%' == *_fmt) {
                    _dst[curr_write_pos++] = '%';
                    ++_fmt;
                    continue;
                }

                FORMAT_ParamFormat format;
                BOOL parse_success = FALSE;
                _fmt = FORMAT_GetParamFormat(_fmt, &format, &parse_success);

                if(!parse_success) {
                    assert_fail();
                }

                // Time to use this format specification...
                /*
                FORMAT_TYPE_STRING   = 0,
                FORMAT_TYPE_CHAR     = 1,
                FORMAT_TYPE_DEC      = 2,
                FORMAT_TYPE_HEX      = 4,
                FORMAT_TYPE_BIN      = 8,
                FORMAT_TYPE_OCT      = 16,
                FORMAT_TYPE_MOD_LONG_LONG = 128,
                FORMAT_TYPE_MOD_UPPERCASE = 256,
                FORMAT_TYPE_UNKNOWN
                */
                if(format.variable_padding) {
                    format.padding = va_arg(args, int32_t);
                }
                if(format.variable_truncate) {
                    format.truncate = va_arg(args, uint32_t);
                }

                uint32_t abs_padding = abs(format.padding);

                if(FORMAT_TRUNCATE_FIT != format.truncate && FORMAT_PADDING_FIT != format.padding) {
                    if(abs_padding < format.truncate) {
                        format.padding = format.truncate;
                    }
                }
                uint64_t num;
                switch (format.type & 0x1F) {
                case FORMAT_TYPE_STRING: {
                    char* str_ptr = va_arg(args, char*);
                    FORMAT_CopyStr(str_ptr, &format.truncate);
                } break;
                case FORMAT_TYPE_CHAR: {
                    g_temp_buf[0] = (char)va_arg(args, int32_t);
                    format.truncate = 1;
                } break;
                case FORMAT_TYPE_UNKNOWN: {
                    assert_fail();
                } break;
                default: {
                    if(format.type & FORMAT_TYPE_MOD_LONG_LONG) {
                        num = va_arg(args, uint64_t);
                    } else {
                        num = va_arg(args, uint32_t);
                        if (!format._unsigned && format.type == FORMAT_TYPE_DEC) {
                            num = (uint64_t)((int64_t)(num << 32) >> 32);
                        }
                    }
                    switch (format.type & 0x1F) {
                    case FORMAT_TYPE_DEC:
                    if (format._unsigned) {
                        FORMAT_WriteNumber(num, &format.truncate, 10, FALSE);
                    }
                    else {
                        FORMAT_WriteNumberSigned((int64_t)num, &format.truncate);
                    }
                    break;
                    case FORMAT_TYPE_HEX:
                    FORMAT_WriteNumber(num, &format.truncate, 16, (BOOL)((format.type & FORMAT_TYPE_MOD_UPPERCASE) == FORMAT_TYPE_MOD_UPPERCASE));
                    break;
                    case FORMAT_TYPE_BIN:
                    FORMAT_WriteNumber(num, &format.truncate, 2, FALSE);
                    break;
                    case FORMAT_TYPE_OCT:
                    FORMAT_WriteNumber(num, &format.truncate, 8, FALSE);
                    break;
                    default:
                        assert_fail();
                    }
                } break;
                }

                if(FORMAT_PADDING_FIT == format.padding || abs_padding < format.truncate) {
                    abs_padding = format.truncate;
                }

                // Data written to temp. buffer truncated to format.truncate
                // It is now time to perform padding + copying to final buffer

                uint32_t num_spaces = abs_padding - format.truncate;

                BOOL show_plus = FALSE;
                if (format.show_plus) {
                    if (FORMAT_TYPE_DEC == (format.type & 0x1F) &&
                        ((int64_t)num > 0 || format._unsigned)) {
                        show_plus = TRUE;
                        if (num_spaces) {
                            num_spaces--;
                        }
                    }
                }

                if (format.show_base && num_spaces) {
                    switch (format.type & 0x1F) {
                    case FORMAT_TYPE_HEX:
                        num_spaces = (num_spaces == 1) ? 0 : num_spaces - 2;
                        break;
                    case FORMAT_TYPE_BIN:
                        num_spaces = (num_spaces == 1) ? 0 : num_spaces - 2;
                        break;
                    case FORMAT_TYPE_OCT:
                        num_spaces--;
                        break;
                    }
                }

                if(format.padding > 0) {
                    while (num_spaces-- && curr_write_pos < _dst_len) {
                        _dst[curr_write_pos++] = ' ';
                    }
                } 

                if (show_plus && curr_write_pos < _dst_len) {
                    _dst[curr_write_pos++] = '+';
                }

                if (format.show_base && curr_write_pos < _dst_len) {
                    switch (format.type & 0x1F) {
                    case FORMAT_TYPE_HEX:
                        _dst[curr_write_pos++] = '0';
                        if (curr_write_pos < _dst_len) {
                            _dst[curr_write_pos++] = 'x';
                        }
                        break;
                    case FORMAT_TYPE_BIN:
                        _dst[curr_write_pos++] = '0';
                        if (curr_write_pos < _dst_len) {
                            _dst[curr_write_pos++] = 'b';
                        }
                        break;
                    case FORMAT_TYPE_OCT:
                        _dst[curr_write_pos++] = 'O';
                        break;
                    }
                }

                uint32_t rem_space = _dst_len - curr_write_pos;
                uint32_t to_copy = (format.truncate + curr_write_pos) > _dst_len ? rem_space : format.truncate;
                uint32_t curr_read_pos = 0;

                while (to_copy) {
                    _dst[curr_write_pos++] = g_temp_buf[curr_read_pos++];
                    to_copy--;
                }

                // Copy from temp to dest

                // If negative padding, add spaces here
                if(format.padding < 0) {
                    while (num_spaces-- && curr_write_pos < _dst_len) {
                        _dst[curr_write_pos++] = ' ';
                    }
                }
            }
        }
    }

    va_end(args);

    return curr_write_pos;
}

uint32_t FORMAT_SnPrintf(char* restrict _dst, uint32_t _dst_len, const char* restrict _fmt, ...) {
    va_list arg_list;
    va_start(arg_list, _fmt);
    uint32_t written = FORMAT_vSnPrintf(_dst, _dst_len, _fmt, arg_list);
    va_end(arg_list);
    return written;
}