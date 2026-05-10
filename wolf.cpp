#include "wolf_common.h"
#include "wolf_chunk.h"
#include "wolf_debugger.h"

int main(int argc, const char* argv[]) {
    Chunk chunk = Chunk();

    chunk.writeConstant(32);
    chunk.code.append(OP_RETURN);

    disassembleChunk(&chunk, "test chunk");
    chunk.free();
    return 0;
}