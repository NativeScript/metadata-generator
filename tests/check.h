#pragma once

#include <cstdio>

inline int failures = 0;

inline void check(bool condition, const char* text, const char* file,
                  int line) {
  if (!condition) {
    std::fprintf(stderr, "%s:%d: %s\n", file, line, text);
    ++failures;
  }
}
#define CHECK(condition) check(condition, #condition, __FILE__, __LINE__)

void testFormat();
