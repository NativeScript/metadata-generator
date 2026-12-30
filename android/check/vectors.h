#if defined(__aarch64__) || defined(__arm__)
#include <arm_neon.h>
#else
#include <immintrin.h>
#endif

#include <stdatomic.h>
#include <stdbool.h>

int count_vectors(const float *values, bool aligned);
