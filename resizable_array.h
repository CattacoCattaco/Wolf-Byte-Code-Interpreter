#ifndef resizable_array_h
#define resizable_array_h

#include "wolf_memory_manager.h"

template<typename T> struct ResizableArray {
    uint16_t min_size;
    int count;
    int capacity;
    T* items;

    ResizableArray(uint16_t start_size = 16) {
        min_size = start_size;
        count = 0;
        capacity = 0;
        items = NULL;
    }

    ResizableArray<T> free() {
        FREE_ARRAY(T, items, capacity);
        return ResizableArray();
    }

    void append(T item) {
        if(capacity < count + 1) {
            int oldCapacity = capacity;
            capacity = GROW_CAPACITY(oldCapacity, min_size);
            items = GROW_ARRAY(T, items, oldCapacity, capacity);
        }

        items[count] = item;
        count++;
    }
};

#endif