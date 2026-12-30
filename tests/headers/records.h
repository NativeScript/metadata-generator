#pragma once

#include "base.h"

struct plain { base_u8 a; base_size size; base_i64 time; long l; };
struct __attribute__((packed)) packed { base_u8 a; base_u32 b; };
#pragma pack(push, 2)
struct packed_to_2 { base_u8 a; base_u32 b; double c; };
#pragma pack(pop)
struct aligned { base_u8 a; base_u32 b __attribute__((aligned(16))); };
struct __attribute__((aligned(64))) aligned_whole { int a; };
struct empty {};

struct bits { unsigned a : 3; unsigned : 2; unsigned b : 5; int : 0; base_u32 c; base_i64 d : 40; };
struct __attribute__((packed)) packed_bits { base_u8 a : 7; unsigned b : 18; };

union number { int i; float f; double d; char bytes[12]; };

struct nested {
  int kind;
  union { int i; double d; } data;
  struct { int x, y; } points[2], *more;
  union {
    int unnamed_i;
    struct { short low, high; };
  };
  struct inner { char c; } named;
  enum { NESTED_A, NESTED_B } state;
};

typedef struct { int width, height; } size_t2;
typedef union { int a; } *union_pointer;
typedef struct alias_tag { int a; } alias;

typedef struct opaque opaque;
opaque* open_opaque(void);

struct list { struct list* next; struct base_point where; const struct opaque* const owner; };
struct flexible { int count; int values[]; };
struct function_table {
  int (*open)(struct function_table* self, const char* name);
  void (*close)(struct function_table* self);
  void (*log)(const char* format, base_va_list arguments);
  base_va_list saved;
};
struct matrix { float m[4][4]; const char* names[3]; };
