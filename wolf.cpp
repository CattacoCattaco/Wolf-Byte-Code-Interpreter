#include <stdio.h>

#include "wolf_common.h"
#include "wolf_chunk.h"
#include "wolf_debugger.h"

int main(int argc, const char* argv[]) {
    Chunk chunk = Chunk();

    chunk.writeConstant(32, 1);
    chunk.writeConstant(35, 1);
    chunk.writeConstant(34, 1);
    chunk.writeConstant(31, 2);
    chunk.writeConstant(33, 2);
    chunk.writeConstant(2, 3);
    chunk.writeByte(OP_RETURN, 4);

    for(int i = 0; i < chunk.lineNumbers.count; i++) {
        printf("{%d, %d}\n", chunk.lineNumbers[i].byteLength, chunk.lineNumbers[i].lineNum);
    }

    disassembleChunk(&chunk, "test chunk");
    chunk.free();
    return 0;
}