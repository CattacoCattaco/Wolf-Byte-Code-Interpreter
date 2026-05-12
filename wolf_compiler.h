#ifndef wolf_compiler_h
#define wolf_compiler_h

#include "wolf_chunk.h"
#include "wolf_vm.h"

bool compile(const char* source, Chunk* chunk);

#endif