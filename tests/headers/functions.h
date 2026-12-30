#ifndef FUNCTIONS_H
#define FUNCTIONS_H

#include "base.h"

void takes_nothing(void);
int no_prototype();
int prototype_later();
int prototype_later(int value);
int names_later(int, const char*);
int names_later(int count, const char* text);

char plain_char(signed char a, unsigned char b);
long long integers(short a, unsigned short b, int c, unsigned d, long e, unsigned long f, unsigned long long g);
_Bool floats(float a, double b, long double c);
base_size sizes(base_i64 a, base_u8 b);

const char* strings(char* out, const char* const* list, char** end);
void parameters_decay(int array[4], int matrix[2][3], int callback(int));

int variadic(const char* format, ...);
int with_va_list(const char* format, base_va_list arguments);
void set_logger(void (*logger)(void* context, const char* format, base_va_list arguments), void* context);
base_callback set_callback(base_callback callback);
int (*returns_function(int which))(const char*);

static inline int inline_static(int a) { return a + 1; }
inline int inline_only(int a) { return a + 2; }
int exported_and_inline(int a);
inline int exported_and_inline(int a) { return a + 3; }

int renamed(void) __asm__("renamed_symbol");
int gone(void) __attribute__((unavailable));
int removed(void) __attribute__((availability(android, introduced = 21, obsoleted = 30)));
int newer(void) __attribute__((availability(android, introduced = 26), availability(ios, introduced = 12.2)));

typedef int function_type(int, base_va_list);
function_type declared_by_typedef;

typedef float vec4 __attribute__((vector_size(16)));
vec4 vectors(vec4 a, _Complex double b);
#ifdef __SIZEOF_INT128__
void wide_integer(__int128* value);
#endif

struct base_point by_value(struct base_point point, enum base_color color);

extern const int library_version;
extern int counters[4];
extern struct { int major, minor; } library_info;

#endif
