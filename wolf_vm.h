#ifndef wolf_vm_h
#define wolf_vm_h

#include <stdio.h>

#include "wolf_chunk.h"
#include "wolf_debugger.h"

typedef enum {
    INTERPRET_OK,
    INTERPRET_COMPILE_ERROR,
    INTERPRET_RUNTIME_ERROR,
} InterpretResult;

struct VM {
    Chunk* chunk;
    uint8_t* ip;

    VM() {
        chunk = new Chunk();
    }

    InterpretResult interpretChunk() {
        ip = chunk->code.items;
        return run();
    }

    InterpretResult run() {
        while(true) {
            #ifdef DEBUG_TRACE_EXECUTION
                disassembleInstruction(chunk, (int)(ip - chunk->code.items));
            #endif

            uint8_t instruction;
            switch (instruction = readByte()) {
                case OP_RETURN: {
                    return INTERPRET_OK;
                }
                case OP_CONSTANT: {
                    Value constant = readConstant();
                    printValue(constant);
                    printf("\n");
                    break;
                }
                case OP_CONSTANT_LONG: {
                    Value constant = readConstantLong();
                    printValue(constant);
                    printf("\n");
                    break;
                }
            }
        }
    }

    uint8_t readByte() {
        return *ip++;
    }

    Value readConstant() {
        return chunk->constants[readByte()];
    }

    Value readConstantLong() {
        int address = ((int) readByte()) << 16;
        address |= ((int) readByte()) << 8;
        address |= ((int) readByte());
        return chunk->constants[address];
    }

    void free() {
        chunk->free();
    }
};

VM& getVM();

#endif