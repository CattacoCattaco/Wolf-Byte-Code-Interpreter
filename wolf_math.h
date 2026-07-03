#ifndef WOLF_MATH_H
#define WOLF_MATH_H

#include <cmath>
#include <vector>

#include "wolf_common.h"

using std::vector;

template<typename T> T min(T a, T b) {
    return a < b ? a : b;
}

template<typename T> T max(T a, T b) {
    return a > b ? a : b;
}

template<typename T,
        std::enable_if_t<std::is_integral<T>::value, bool> = true
        > bool mult_will_overflow (T a, T b) {
    if(a == 0 || b == 0) {
        return false;
    }

    char product = (a * b);
    if(product / a == b) {
        return false;
    }

    return true;
}

template<typename T,
        std::enable_if_t<std::is_integral<T>::value, bool> = true
        > T pow(T b, T x) {
    if(x == 0) return 1;
    if(x == 1) return b;

    if(x < 0) return 0;

    T tmp = pow<T>(b, x/2);
    if (x % 2 == 0) return tmp * tmp;
    else return b * tmp * tmp;
}

template<typename T,
        std::enable_if_t<std::is_integral<T>::value, bool> = true
        > T log(T b, T n) {
    if(b < 2) {
        return -1;
    }

    T power =  1;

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

    return -2;
}

vector<uint8_t> getIntBytes(uint64_t intValue, uint8_t byteCount);
uint64_t getBytesAsInt(vector<uint8_t> bytes);

#endif