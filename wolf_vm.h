#ifndef wolf_vm_h
#define wolf_vm_h

#include <stdio.h>
#include <cmath>

#include "wolf_common.h"
#include "wolf_chunk.h"
#include "resizable_array.h"
#include "wolf_debugger.h"
#include "wolf_value.h"
#include "wolf_compiler.h"

typedef enum {
    INTERPRET_OK,
    INTERPRET_COMPILE_ERROR,
    INTERPRET_RUNTIME_ERROR,
} InterpretResult;

struct VM {
    Chunk* chunk;
    uint8_t* ip;
    ResizableArray<Value> stack;

    VM() {
        chunk = new Chunk();
        stack = stack.free();
    }

    InterpretResult interpretChunk() {
        ip = chunk->code.items;
        return run();
    }

    InterpretResult run() {
        while(true) {
            #ifdef DEBUG_TRACE_EXECUTION
                printf("          ");
                for (int i = 0; i < stack.count; i++) {
                    printf("[ ");
                    printValue(stack[i]);
                    printf(" ]");
                }
                printf("\n");
                disassembleInstruction(chunk, (int)(ip - chunk->code.items));
            #endif

            uint8_t instruction;
            switch (instruction = readByte()) {
                case OP_RETURN: {
                    printValue(stack.pop());
                    printf("\n");
                    return INTERPRET_OK;
                }
                case OP_CONSTANT: {
                    Value constant = readConstant();
                    stack.append(constant);
                    break;
                }
                case OP_CONSTANT_LONG: {
                    Value constant = readConstantLong();
                    stack.append(constant);
                    break;
                }
                case OP_NEGATE: {
                    stack[-1] = -stack[-1];
                    break;
                }
                case OP_BIT_NOT: {
                    stack[-1] = ~stack[-1];
                    break;
                }
                case OP_ADD: {
                    Value a = stack.pop();
                    stack[-1] += a;
                    break;
                }
                case OP_MULTIPLY: {
                    Value a = stack.pop();
                    stack[-1] *= a;
                    break;
                }
                case OP_DIVIDE: {
                    Value a = stack.pop();
                    stack[-1] /= a;
                    break;
                }
                case OP_EXPONENTIATE: {
                    Value a = stack.pop();
                    stack[-1] = pow(stack[-1], a);
                    break;
                }
                case OP_BIT_AND: {
                    Value a = stack.pop();
                    stack[-1] &= a;
                    break;
                }
                case OP_BIT_OR: {
                    Value a = stack.pop();
                    stack[-1] |= a;
                    break;
                }
                case OP_BIT_XOR: {
                    Value a = stack.pop();
                    stack[-1] ^= a;
                    break;
                }
                case OP_LEFT_SHIFT: {
                    Value a = stack.pop();
                    stack[-1] <<= a;
                    break;
                }
                case OP_RIGHT_SHIFT: {
                    Value a = stack.pop();
                    stack[-1] >>= a;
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
        ip = NULL;
        stack.free();
    }
};

VM& getVM();
InterpretResult run(const char* source);

#endif