#ifndef wolf_vm_h
#define wolf_vm_h

#include <stdio.h>
#include <cmath>

#include "wolf_common.h"
#include "wolf_math.h"
#include "wolf_chunk.h"
#include "wolf_resizable_array.h"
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
                case OP_TERNARY: {
                    Value cond = stack.pop();
                    Value falseResult = stack.pop();

                    if(!getBool(cond)) {
                        stack[-1] = falseResult;
                    }
                    break;
                }
                case OP_PRINT_BOOL: {
                    printBool(stack.pop());
                    printf("\n");
                    return INTERPRET_OK;
                }
                case OP_NEGATE_CHAR: {
                    Value a = stack[-1];
                    stack[-1] = newCharValue(-getChar(a));
                    break;
                }
                case OP_NOT_BYTE: {
                    Value a = stack[-1];
                    stack[-1] = newCharValue(~getChar(a));
                    break;
                }
                case OP_ADD_CHAR: {
                    Value b = stack.pop();
                    Value a = stack[-1];
                    stack[-1] = newCharValue(getChar(a) + getChar(b));
                    break;
                }
                case OP_MULTIPLY_CHAR: {
                    Value b = stack.pop();
                    Value a = stack[-1];
                    stack[-1] = newCharValue(getChar(a) * getChar(b));
                    break;
                }
                case OP_DIVIDE_CHAR: {
                    Value b = stack.pop();
                    Value a = stack[-1];
                    stack[-1] = newCharValue(getChar(a) / getChar(b));
                    break;
                }
                case OP_EXPONENTIATE_CHAR: {
                    Value b = stack.pop();
                    Value a = stack[-1];
                    stack[-1] = newCharValue(pow(getChar(a), getChar(b)));
                    break;
                }
                case OP_AND_BYTE: {
                    Value b = stack.pop();
                    Value a = stack[-1];
                    stack[-1] = newCharValue(getChar(a) & getChar(b));
                    break;
                }
                case OP_OR_BYTE: {
                    Value b = stack.pop();
                    Value a = stack[-1];
                    stack[-1] = newCharValue(getChar(a) | getChar(b));
                    break;
                }
                case OP_XOR_BYTE: {
                    Value b = stack.pop();
                    Value a = stack[-1];
                    stack[-1] = newCharValue(getChar(a) ^ getChar(b));
                    break;
                }
                case OP_LEFT_SHIFT_BYTE: {
                    Value b = stack.pop();
                    Value a = stack[-1];
                    stack[-1] = newCharValue(getChar(a) << getChar(b));
                    break;
                }
                case OP_RIGHT_SHIFT_BYTE: {
                    Value b = stack.pop();
                    Value a = stack[-1];
                    stack[-1] = newCharValue(getChar(a) >> getChar(b));
                    break;
                }
                case OP_PRINT_CHAR: {
                    printChar(stack.pop());
                    printf("\n");
                    return INTERPRET_OK;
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
                case OP_PRINT_INT: {
                    printInt(stack.pop());
                    printf("\n");
                    return INTERPRET_OK;
                }
                case OP_NEGATE_FLOAT: {
                    Value a = stack[-1];
                    stack[-1] = newFloatValue(-getFloat(a));
                    break;
                }
                case OP_NOT_FLOAT: {
                    uint32_t* result;
                    memcpy(result, stack[-1], 4);
                    uint32_t negated = ~*result;
                    result = &negated;
                    memcpy(stack[-1], result, 4);
                    break;
                }
                case OP_ADD_FLOAT: {
                    Value b = stack.pop();
                    Value a = stack[-1];
                    stack[-1] = newFloatValue(getFloat(a) + getFloat(b));
                    break;
                }
                case OP_MULTIPLY_FLOAT: {
                    Value b = stack.pop();
                    Value a = stack[-1];
                    stack[-1] = newFloatValue(getFloat(a) * getFloat(b));
                    break;
                }
                case OP_DIVIDE_FLOAT: {
                    Value b = stack.pop();
                    Value a = stack[-1];
                    stack[-1] = newFloatValue(getFloat(a) / getFloat(b));
                    break;
                }
                case OP_EXPONENTIATE_FLOAT: {
                    Value b = stack.pop();
                    Value a = stack[-1];
                    stack[-1] = newFloatValue(pow(getFloat(a), getFloat(b)));
                    break;
                }
                case OP_AND_FLOAT: {
                    uint32_t* b;
                    memcpy(b, stack.pop(), 4);
                    uint32_t* a;
                    memcpy(a, stack[-1], 4);
                    uint32_t anded = *a & *b;
                    memcpy(stack[-1], &anded, 4);
                    break;
                }
                case OP_OR_FLOAT: {
                    uint32_t* b;
                    memcpy(b, stack.pop(), 4);
                    uint32_t* a;
                    memcpy(a, stack[-1], 4);
                    uint32_t ored = *a | *b;
                    memcpy(stack[-1], &ored, 4);
                    break;
                }
                case OP_XOR_FLOAT: {
                    uint32_t* b;
                    memcpy(b, stack.pop(), 4);
                    uint32_t* a;
                    memcpy(a, stack[-1], 4);
                    uint32_t xored = *a ^ *b;
                    memcpy(stack[-1], &xored, 4);
                    break;
                }
                case OP_LEFT_SHIFT_FLOAT: {
                    char b = getChar(stack.pop());
                    uint32_t* a;
                    memcpy(a, stack[-1], 4);
                    uint32_t shifted = *a << b;
                    memcpy(stack[-1], &shifted, 4);
                    break;
                }
                case OP_RIGHT_SHIFT_FLOAT: {
                    char b = getChar(stack.pop());
                    uint32_t* a;
                    memcpy(a, stack[-1], 4);
                    uint32_t shifted = *a >> b;
                    memcpy(stack[-1], &shifted, 4);
                    break;
                }
                case OP_PRINT_FLOAT: {
                    printFloat(stack.pop());
                    printf("\n");
                    return INTERPRET_OK;
                }
                case OP_CHAR_TO_INT: {
                    char old = getChar(stack[-1]);
                    stack[-1] = newIntValue(static_cast<int64_t>(old));
                    break;
                }
                case OP_INT_TO_FLOAT: {
                    int64_t old = getInt(stack[-1]);
                    stack[-1] = newFloatValue(static_cast<float>(old));
                    break;
                }
                case OP_INT_TO_CHAR: {
                    int64_t old = getInt(stack[-1]);
                    stack[-1] = newCharValue(static_cast<char>(old));
                    break;
                }
                case OP_FLOAT_TO_INT: {
                    float old = getFloat(stack[-1]);
                    stack[-1] = newFloatValue(static_cast<int64_t>(old));
                    break;
                }
                case OP_CHAR_TO_BOOL: {
                    char old = getChar(stack[-1]);
                    stack[-1] = newBoolValue(old != 0);
                    break;
                }
                case OP_INT_TO_BOOL: {
                    int64_t old = getInt(stack[-1]);
                    stack[-1] = newBoolValue(old != 0);
                    break;
                }
                case OP_FLOAT_TO_BOOL: {
                    int64_t old = getFloat(stack[-1]);
                    stack[-1] = newBoolValue(old != 0.0f);
                    break;
                }
                case OP_BOOL_TO_CHAR: {
                    bool old = getBool(stack[-1]);
                    stack[-1] = newCharValue(old ? 1 : 0);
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