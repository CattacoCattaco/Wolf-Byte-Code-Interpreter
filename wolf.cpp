#include <stdio.h>

#include "wolf_common.h"
#include "wolf_chunk.h"
#include "wolf_debugger.h"
#include "wolf_vm.h"

int main(int argc, const char* argv[]) {
    getVM() = VM();

    Chunk chunk = Chunk();

    chunk.writeConstant(33, 1);
    chunk.writeByte(OP_NEGATE, 1);
    chunk.writeConstant(35, 1);
    chunk.writeByte(OP_ADD, 1);
    chunk.writeConstant(34, 1);
    chunk.writeByte(OP_MULTIPLY, 1);
    chunk.writeConstant(31, 2);
    chunk.writeByte(OP_NEGATE, 1);
    chunk.writeByte(OP_ADD, 1);
    chunk.writeConstant(32, 2);
    chunk.writeByte(OP_NEGATE, 1);
    chunk.writeByte(OP_ADD, 1);
    chunk.writeConstant(2, 3);
    chunk.writeByte(OP_EXPONENTIATE, 1);
    chunk.writeByte(OP_RETURN, 4);

    disassembleChunk(&chunk, "test chunk");

    getVM().chunk = &chunk;
    getVM().interpretChunk();

    getVM().free();
    chunk.free();
    return 0;
}