#ifndef wolf_memory_manager_h
#define wolf_memory_manager_h

#include <stdio.h>

#include "wolf_common.h"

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

void addObjectStackAddress(uint64_t address);
bool hasObjectStackAddress(int64_t offsetFromTop = 0);
uint64_t getObjectStackAddress(int64_t offsetFromTop = 0);
void setObjectStackAddress(int64_t offsetFromTop, uint64_t address);
void popObjectStackAddress();

void registerObject(Object* object);
void freeObject(Object* object);

void markObject(Object* object);
void markChunk(Chunk* chunk);
void markRoots();
void markObectReferences(Object* object);
void traceReferences();
void deleteUnmarked();
void collectGarbage();

void pauseGC();
void unpauseGC();

void checkHeap();

#endif