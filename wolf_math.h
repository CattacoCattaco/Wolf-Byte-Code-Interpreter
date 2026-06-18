#ifndef WOLF_MATH_H
#define WOLF_MATH_H

#include <cmath>

#include "wolf_common.h"

bool mult_will_overflow(char a, char b);
bool mult_will_overflow(int64_t a, int64_t b);

char pow(char b, char x);
int64_t pow(int64_t b, int64_t x);

char log(char b, char n);
int64_t log(int64_t b, int64_t n);

#endif