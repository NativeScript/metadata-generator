#pragma once

#include "base.h"

enum color { RED, GREEN = 5, BLUE };
enum negative { MINUS = -1, PLUS = 1 };
enum wide { WIDE_LOW = 1, WIDE_HIGH = 0x7fffffffffffffffLL };
enum wide_unsigned { WIDE_MAX = 0xffffffffffffffffULL };
enum unsigned_32 { TOP_BIT = 0x80000000u };
typedef enum { MODE_A = 1, MODE_B = 2 } mode;
enum { UNNAMED_ONE = 1, UNNAMED_BIG = 0xffffffffu };
#define UNNAMED_ONE UNNAMED_ONE

static const int static_int = 7;
static const double static_double = 0.1;
static const char* const static_text = "text";
static const char static_array[] = "text";
static int static_mutable = 3;

#define EMPTY
#define SELF SELF
#define ZERO 0
#define FLAG (1u << 4)
#define NEGATIVE (-3)
#define MAX_U64 0xffffffffffffffffULL
#define MIN_I64 (-0x7fffffffffffffffLL - 1)
#define SIZE_OF_LONG sizeof(long)
#define CHARACTER 'a'
#define TENTH 0.1
#define TENTH_F 0.1f
#define HUGE 1e300
#define MINUS_INFINITY (-__builtin_inf())
#define NOT_A_NUMBER (-__builtin_nan(""))
#define NAME "constants"
#define JOINED "a" "b\n\"" "\xc3\xa9"
#define WIDE_NAME L"wide"
#define OTHER_MACRO (FLAG | ZERO)
#define ENUM_VALUE GREEN
#define CAST ((unsigned char)300)
#define CALL(x) ((x) + 1)
#define CALLED CALL(2)
#define NULL_POINTER ((void*)0)
#define A_TYPE unsigned int
#define UNDEFINED_LATER 1
#undef UNDEFINED_LATER

#define BEFORE_UNBALANCED 1
#define OPEN_BRACE {
#define OPEN_PAREN (1 +
#define CLOSE_PAREN 1)
#define NESTED_OPEN OPEN_PAREN 2
#define SEMICOLON 1; int injected = 2
#define PAIR 1, 2
#define INITIALIZER { 0 }
#define STATEMENT do { } while (0)
#define AFTER_UNBALANCED 2
