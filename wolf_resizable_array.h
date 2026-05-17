#ifndef wolf_resizable_array_h
#define wolf_resizable_array_h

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

    T& operator[](signed int index) {
        if(index >= count || index <= -count) {
            return items[0];
        }
        else if(index >= 0) {
            return items[index];
        }
        else {
            return items[count + index];
        }
    }

    void append(T item) {
        if(capacity < count + 1) {
            int oldCapacity = capacity;
            capacity = GROW_CAPACITY(oldCapacity, min_size);
            items = RESIZE_ARRAY(T, items, oldCapacity, capacity);
        }

        items[count] = item;
        count++;
    }

    T pop() {
        T returnValue = items[count - 1];

        if(capacity >> 1 > count - 1) {
            int oldCapacity = capacity;
            capacity = SHRINK_CAPACITY(oldCapacity, min_size);
            items = RESIZE_ARRAY(T, items, oldCapacity, capacity);
        }

        count--;
        return returnValue;
    }
};

#endif