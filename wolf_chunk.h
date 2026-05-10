#ifndef wolf_chunk_h
#define wolf_chunk_h

#include "wolf_common.h"
#include "resizable_array.h"
#include "wolf_value.h"

typedef enum {
    OP_CONSTANT,
    OP_CONSTANT_LONG,
    OP_RETURN,
} OpCode;

struct Chunk {
    ResizableArray<uint8_t> code;
    ResizableArray<Value> constants;

    Chunk() {
        code = ResizableArray<uint8_t>(32);
        constants = ResizableArray<Value>(16);
    }

    void writeConstant(Value value) {
        int address = appendConstant(value);
        if(address <= 255) {
            code.append(OP_CONSTANT);
            code.append(address);

        }
        else if (address < (1 << 24)) {
            code.append(OP_CONSTANT_LONG);
            uint8_t byte_0 = address >> 16;
            uint8_t byte_1 = (address ^ (byte_0 << 16)) >> 8;
            uint8_t byte_2 = address ^ ((byte_0 << 16) | (byte_1 << 8));
            code.append(byte_0);
            code.append(byte_1);
            code.append(byte_2);
        }
    }

    int appendConstant(Value value) {
        constants.append(value);
        return constants.count - 1;
    }

    void free() {
        code = code.free();
        constants = constants.free();
    }
};

#endif