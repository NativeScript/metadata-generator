#pragma once

#include "base.h"

/* A prototype is the first to mention it. */
int takes_later(struct later*);
struct later {
  int a;
};
int takes_later_too(struct later*);

struct stat {
  int size;
};
int stat(const char* path, struct stat* result);
struct both {
  int a;
};
typedef struct {
  int b;
} both;
both use_both(struct both);
#define takes_later takes_later

struct class {
  int in;
  struct class* class;
};
struct number {
  int number;
};
union string {
  int i;
};
enum delete { delete_first, delete_second };
typedef unsigned object;
typedef unsigned id;
int with(struct class* let, struct number, union string interface,
         enum delete function, object, id);
extern int let;

typedef enum { FRUIT_APPLE, FRUIT_PEAR = 3 } fruit;
typedef enum day { DAY_1ST, DAY_2ND } day;
fruit pick(day);

typedef int (*comparator)(const void*, const void*);
typedef void logger(void* context, const char* format, ...);
void sort(comparator);
void set_logger(logger* logger, void* context);
void both_ways(logger* const* loggers);

/* As glibc does for the constants of its enums. */
enum named { NAMED_A, NAMED_B };
#define NAMED_A NAMED_A
#define NAMED_B 1
