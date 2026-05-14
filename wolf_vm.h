#ifndef wolf_vm_h
#define wolf_vm_h

#include <stdio.h>
#include <cmath>

#include "wolf_common.h"
#include "wolf_math.h"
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
                    printInt(stack[i]);
                    printf(" ]");
                }
                printf("\n");
                disassembleInstruction(chunk, (int)(ip - chunk->code.items));
            #endif

            uint8_t instruction;
            switch (instruction = readByte()) {
                case OP_RETURN: {
                    printInt(stack.pop());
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
                case OP_NEGATE_INT: {
                    Value a = stack[-1];
                    stack[-1] = newIntValue(-getInt(a));
                    break;
                }
                case OP_NOT_INT: {
                    Value a = stack[-1];
                    stack[-1] = newIntValue(~getInt(a));
                    break;
                }
                case OP_ADD_INT: {
                    Value b = stack.pop();
                    Value a = stack[-1];
                    stack[-1] = newIntValue(getInt(a) + getInt(b));
                    break;
                }
                case OP_MULTIPLY_INT: {
                    Value b = stack.pop();
                    Value a = stack[-1];
                    stack[-1] = newIntValue(getInt(a) * getInt(b));
                    break;
                }
                case OP_DIVIDE_INT: {
                    Value b = stack.pop();
                    Value a = stack[-1];
                    stack[-1] = newIntValue(getInt(a) / getInt(b));
                    break;
                }
                case OP_EXPONENTIATE_INT: {
                    Value b = stack.pop();
                    Value a = stack[-1];
                    stack[-1] = newIntValue(pow(getInt(a), getInt(b)));
                    break;
                }
                case OP_AND_INT: {
                    Value b = stack.pop();
                    Value a = stack[-1];
                    stack[-1] = newIntValue(getInt(a) & getInt(b));
                    break;
                }
                case OP_OR_INT: {
                    Value b = stack.pop();
                    Value a = stack[-1];
                    stack[-1] = newIntValue(getInt(a) | getInt(b));
                    break;
                }
                case OP_XOR_INT: {
                    Value b = stack.pop();
                    Value a = stack[-1];
                    stack[-1] = newIntValue(getInt(a) ^ getInt(b));
                    break;
                }
                case OP_LEFT_SHIFT_INT: {
                    Value b = stack.pop();
                    Value a = stack[-1];
                    stack[-1] = newIntValue(getInt(a) << getInt(b));
                    break;
                }
                case OP_RIGHT_SHIFT_INT: {
                    Value b = stack.pop();
                    Value a = stack[-1];
                    stack[-1] = newIntValue(getInt(a) >> getInt(b));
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