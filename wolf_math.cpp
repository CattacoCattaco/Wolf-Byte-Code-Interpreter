#include <stdio.h>

#include "wolf_math.h"

char pow(char b, char x) {
    if(x == 0) return 1;
    if(x == 1) return x;

    if(x < 0) return 0;

    char tmp = pow(b, x/2);
    if (x%2 == 0) return tmp * tmp;
    else return b * tmp * tmp;
}

int64_t pow(int64_t b, int64_t x) {
    if(x == 0) return 1;
    if(x == 1) return b;

    if(x < 0) return 0;

    int64_t tmp = pow(b, x/2);

    if (x%2 == 0) return tmp * tmp;
    else return b * tmp * tmp;
}