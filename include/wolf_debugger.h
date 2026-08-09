#ifndef wolf_debugger_h
#define wolf_debugger_h

#include "wolf_chunk.h"

void disassembleChunk(Chunk* chunk, const char* name);
int disassembleInstruction(Chunk* chunk, int offset);

#endif