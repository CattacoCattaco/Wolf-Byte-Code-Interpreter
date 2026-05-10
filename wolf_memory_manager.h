#ifndef wolf_memory_manager_h
#define wolf_memory_manager_h

#include "wolf_common.h"

#define GROW_CAPACITY(capacity, min_size) \
    (capacity < min_size ? min_size : capacity * 2)

#define GROW_ARRAY(type, pointer, oldCount, newCount) \
    (type*)reallocate(pointer, sizeof(type) * (oldCount), \
        sizeof(type) * (newCount))

#define FREE_ARRAY(type, pointer, oldCount) \
    reallocate(pointer, sizeof(type) * (oldCount), 0)

void* reallocate(void* pointer, size_t oldSize, size_t newSize);

#endif