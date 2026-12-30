/* Included by the other headers, never listed: only what they use of it is read. */
#ifndef BASE_H
#define BASE_H

typedef __UINT8_TYPE__ base_u8;
typedef __UINT32_TYPE__ base_u32;
typedef __INT64_TYPE__ base_i64;
typedef __SIZE_TYPE__ base_size;
typedef __builtin_va_list base_va_list;
typedef int (*base_callback)(void* context, int code);

struct base_point { double x, y; };
enum base_color { BASE_RED, BASE_GREEN = 5 };

struct base_unused { int a; };
int base_not_exported(void);
#define BASE_NOT_EXPORTED 1

#endif
