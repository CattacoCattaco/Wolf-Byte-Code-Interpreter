#ifndef wolf_chunk_h
#define wolf_chunk_h

#include "wolf_common.h"
#include "wolf_memory_manager.h"

typedef enum {
    OP_RETURN,
} OpCode;

typedef struct {
    int count;
    int capacity;
    uint8_t* code;
} Chunk;

void initChunk(Chunk* chunk);
void freeChunk(Chunk* chunk);
void writeToChunk(Chunk* chunk, uint8_t byte);

#endif