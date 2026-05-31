#include "wolf_dictionary.h"

template<typename T> uint32_t hash(T value) {
    uint32_t hash = 2166136261u;
    uint8_t* bytes = (uint8_t*)malloc(sizeof(value));
    memcpy(bytes, &value, sizeof(value));

    for(int i = 0; i < length; i++) {
        hash ^= bytes[i];
        hash *= 16777619;
    }

    return hash;
}