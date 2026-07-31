#ifndef wolf_memory_manager_h
#define wolf_memory_manager_h

#include "wolf_common.h"

#ifdef DEBUG_LOG_GC
#include <stdio.h>
#include "wolf_debugger.h"
#endif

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

struct Object;
struct Chunk;

void registerObject(Object* object);
void freeObject(Object* object);

void markObject(Object* object);
void markChunk(Chunk* chunk);
void markRoots();
void markObectReferences(Object* object);
void traceReferences();
void deleteUnmarked();
void collectGarbage();

void checkHeap();

#endif