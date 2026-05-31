#ifndef wolf_memory_manager_h
#define wolf_memory_manager_h

#include "wolf_common.h"

#define ALLOCATE(type, count) \
    (type*) malloc(sizeof(type) * (count))

#define GROW_CAPACITY(capacity, min_size) \
    (capacity < min_size ? min_size : capacity << 1)

#define SHRINK_CAPACITY(capacity, min_size) \
    (capacity >> 1 < min_size ? min_size : capacity >> 1)

#define RESIZE_ARRAY(type, pointer, oldCount, newCount) \
    (type*)reallocate(pointer, sizeof(type) * (oldCount), \
        sizeof(type) * (newCount))

#define FREE_ARRAY(type, pointer, oldCount) \
    reallocate(pointer, sizeof(type) * (oldCount), 0)

void* reallocate(void* pointer, size_t oldSize, size_t newSize);

#endif