#include <stdio.h>

#include "wolf_math.h"

bool mult_will_overflow(char a, char b) {
    if(a == 0 || b == 0) {
        return false;
    }

    char product = (a * b);
    if(product / a == b) {
        return false;
    }

    return true;
}

bool mult_will_overflow(int64_t a, int64_t b) {
    if(a == 0 || b == 0) {
        return false;
    }

    char product = (a * b);
    if(product / a == b) {
        return false;
    }

    return true;
}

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

char log(char b, char n) {
    if(b < 2) {
        return -1;
    }

    char power =  1;

    for(uint8_t x = 0; x < 9; x++) {
        if(power == n) {
            return x;
        }

        if(power > n) {
            return x - 1;
        }

        if(mult_will_overflow(power, b)) {
            return x + 1;
        }

        power *= b;
    }

    return 8;
}

int64_t log(int64_t b, int64_t n) {
    if(b < 2) {
        return -1;
    }

    int64_t power = 1;
    
    for(uint8_t x = 0; x < 65; x++) {
        if(power == n) {
            return x;
        }

        if(power > n) {
            return x - 1;
        }

        if(mult_will_overflow(power, b)) {
            return x + 1;
        }

        power *= b;
    }

    return 64;
}