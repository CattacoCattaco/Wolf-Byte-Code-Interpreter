#ifndef wolf_vm_h
#define wolf_vm_h

#include <stdio.h>
#include <vector>

#include "wolf_common.h"
#include "wolf_math.h"
#include "wolf_chunk.h"
#include "wolf_debugger.h"
#include "wolf_value.h"
#include "wolf_string_deduplicator.h"
#include "wolf_type_converter.h"
#include "wolf_compiler.h"

using std::vector;

typedef enum {
    INTERPRET_OK,
    INTERPRET_COMPILE_ERROR,
    INTERPRET_RUNTIME_ERROR,
} InterpretResult;

struct VM {
    Chunk* chunk;
    size_t index;
    vector<Value> stack;
    uint32_t funcStackOffset = 0;
    StringDeduplicator stringDeduplicator;

    VM() {
        chunk = nullptr;
        index = 0;
        stack = {};
        stringDeduplicator = StringDeduplicator();
    }

    void runtimeError(int lineNum, const char* message) {
        fprintf(stderr, "[line %d] Error: %s\n", lineNum, message);
    }

    bool currentVarHasDepth(int stackSize, uint8_t depth) {
        int64_t varTypeAndDepth = getInt(stack[stackSize - 3]);

        return varTypeAndDepth >> 8 == depth;
    }

    uint8_t getCurrentVarTypeTag(int stackSize) {
        int64_t varTypeAndDepth = getInt(stack[stackSize - 3]);

        return varTypeAndDepth ^ (varTypeAndDepth >> 8 << 8);
    }

    void endBlock(uint8_t depth) {
        int stackSize = stack.size();

        printf("Deleting local vars:\n");
        while(currentVarHasDepth(stackSize, depth) && stack.size() > funcStackOffset) {
            Value value = stack[stackSize - 1];
            Value identifier = stack[stackSize - 2];
            uint8_t typeTag = getCurrentVarTypeTag(stackSize);

            char* name = getString(identifier);
            Type* type = getTagType(typeTag);

            printf("%s (%s): ", getString(identifier), type->name);
            switch(typeTag) {
                case TAG_BOOL: {
                    printBool(value);
                    break;
                }
                case TAG_STRING: {
                    char* string = getString(value);
                    printf("\"%s\"", string);
                    delete[] string;
                    break;
                }
                case TAG_CHAR: {
                    printChar(value);
                    break;
                }
                case TAG_INT: {
                    printInt(value);
                    break;
                }
                case TAG_FLOAT: {
                    printFloat(value);
                    break;
                }
            }
            printf("\n");

            if(type == &typeString) {
                stringDeduplicator.removeReference(value, 0);
            }
            else if(type == &typeAny && ((TaggedValue*) value.object)->tagType == &typeString) {
                stringDeduplicator.removeReference(detagValue(value), 1);
            }

            stack.pop_back();
            if(getTopObjectStackAddress() == stack.size() - 1) {
                popObjectStackAddress();
            }
            stack.pop_back();
            if(getTopObjectStackAddress() == stack.size() - 1) {
                popObjectStackAddress();
            }
            stack.pop_back();
            stackSize -= 3;

            delete[] name;
        }
        printf("\n");
    }

    InterpretResult run() {
        while(true) {
            #ifdef DEBUG_TRACE_EXECUTION
                printf("          ");
                for (int i = 0; i < stack.size(); i++) {
                    printf("[ ");
                    printInt(stack[i]);
                    printf(" ]");
                }
                printf("\n");
                disassembleInstruction(chunk, index);
            #endif

            size_t stackStartSize = stack.size();
            uint8_t instruction;
            switch (instruction = readByte()) {
                case OP_RETURN: {
                    uint8_t depth = readByte();

                    for(uint8_t i = depth; i > 0; i--) {
                        endBlock(i);
                    }
                    
                    return INTERPRET_OK;
                }
                case OP_RETURN_VALUE: {
                    uint8_t depth = readByte();
                    
                    if(depth == 0) {
                        return INTERPRET_OK;
                    }
                    
                    Value returnValue = stack.back();
                    stack.pop_back();

                    for(uint8_t i = depth; i > 0; i--) {
                        endBlock(i);
                    }

                    stack.push_back(returnValue);
                    
                    return INTERPRET_OK;
                }
                case OP_CONSTANT: {
                    Value constant = readConstant();
                    stack.push_back(constant);
                    break;
                }
                case OP_CONSTANT_LONG: {
                    Value constant = readConstantLong();
                    stack.push_back(constant);
                    break;
                }
                case OP_TERNARY: {
                    Value cond = stack[stackStartSize - 1];
                    Value falseResult = stack[stackStartSize - 2];
                    stack.pop_back();
                    stack.pop_back();

                    if(!getBool(cond)) {
                        stack[stackStartSize - 3] = falseResult;
                    }
                    break;
                }
                case OP_NOT_INT: {
                    Value a = stack[stackStartSize - 1];
                    stack[stackStartSize - 1] = newIntValue(~getInt(a));
                    break;
                }
                case OP_BIT_NOT_TAGGED: {
                    Value a = stack[stackStartSize - 1];

                    TaggedValue* taggedValueA = (TaggedValue*) a.object;

                    uint8_t typeTag = getTypeTag(taggedValueA->tagType);
                    Value detagged = detagValue(a);
                    switch(typeTag) {
                        case TAG_CHAR: {
                            stack[stackStartSize - 1] = tagValue(&typeChar,
                                    newCharValue(~getChar(detagged)));
                            break;
                        }
                        case TAG_INT: {
                            stack[stackStartSize - 1] = tagValue(&typeInt,
                                    newIntValue(~getInt(detagged)));
                            break;
                        }
                        default: {
                            char* errorMessage = new char[29];
                            strcpy(errorMessage, "No definition of ~ for type ");
                            strcat(errorMessage, getTagType(typeTag)->name);
                            strcat(errorMessage, ".\n");
                            runtimeError(chunk->getLine(index), errorMessage);
                            delete[] errorMessage;
                            return INTERPRET_RUNTIME_ERROR;
                        }
                    }
                    break;
                }
                case OP_NEGATE_INT: {
                    Value a = stack[stackStartSize - 1];
                    stack[stackStartSize - 1] = newIntValue(-getInt(a));
                    break;
                }
                case OP_NEGATE_FLOAT: {
                    Value a = stack[stackStartSize - 1];
                    stack[stackStartSize - 1] = newFloatValue(-getFloat(a));
                    break;
                }
                case OP_NEGATE_TAGGED: {
                    Value a = stack[stackStartSize - 1];

                    TaggedValue* taggedValueA = (TaggedValue*) a.object;

                    uint8_t typeTag = getTypeTag(taggedValueA->tagType);
                    Value detagged = detagValue(a);
                    switch(typeTag) {
                        case TAG_CHAR: {
                            stack[stackStartSize - 1] = tagValue(&typeChar,
                                    newCharValue(-getChar(detagged)));
                            break;
                        }
                        case TAG_INT: {
                            stack[stackStartSize - 1] = tagValue(&typeInt,
                                    newIntValue(-getInt(detagged)));
                            break;
                        }
                        case TAG_FLOAT: {
                            stack[stackStartSize - 1] = tagValue(&typeFloat, 
                                    newFloatValue(-getFloat(detagged)));
                            break;
                        }
                        default: {
                            char* errorMessage = new char[29];
                            strcpy(errorMessage, "No definition of - for type ");
                            strcat(errorMessage, getTagType(typeTag)->name);
                            strcat(errorMessage, ".\n");
                            runtimeError(chunk->getLine(index), errorMessage);
                            delete[] errorMessage;
                            return INTERPRET_RUNTIME_ERROR;
                        }
                    }
                    break;
                }
                case OP_ADD_INT: {
                    Value b = stack[stackStartSize - 1];
                    stack.pop_back();
                    Value a = stack[stackStartSize - 2];
                    stack[stackStartSize - 2] = newIntValue(getInt(a) + getInt(b));
                    break;
                }
                case OP_ADD_FLOAT: {
                    Value b = stack[stackStartSize - 1];
                    stack.pop_back();
                    Value a = stack[stackStartSize - 2];
                    stack[stackStartSize - 2] = newFloatValue(getFloat(a) + getFloat(b));
                    break;
                }
                case OP_CONCATENATE: {
                    Value b = stack[stackStartSize - 1];
                    stack.pop_back();
                    Value a = stack[stackStartSize - 2];

                    char* resultString = getString(a);
                    char* bString = getString(b);
                    strcat(resultString, bString);
                    delete[] bString;

                    stringDeduplicator.removeReference(a, 0);
                    stringDeduplicator.removeReference(b, 0);
                    
                    stack[stackStartSize - 2] = newStringValue(resultString);
                    stack[stackStartSize - 2] = stringDeduplicator.addReference(
                            stack[stackStartSize - 2]);
                    break;
                }
                case OP_ADD_TAGGED: {
                    Value b = stack[stackStartSize - 1];
                    TaggedValue* taggedValueB = (TaggedValue*) b.object;
                    uint8_t bTypeTag = getTypeTag(taggedValueB->tagType);
                    Value bDetagged = detagValue(b);
                    stack.pop_back();

                    Value a = stack[stackStartSize - 2];
                    TaggedValue* taggedValueA = (TaggedValue*) a.object;
                    uint8_t aTypeTag = getTypeTag(taggedValueA->tagType);
                    Value aDetagged = detagValue(a);

                    Value result;

                    switch(aTypeTag) {
                        case TAG_STRING: {
                            char* aValue = getString(aDetagged);
                            stringDeduplicator.removeReference(a, 0);

                            switch(bTypeTag) {
                                case TAG_STRING: {
                                    char* bValue = getString(bDetagged);
                                    stringDeduplicator.removeReference(b, 0);

                                    char* resultString = aValue;
                                    strcat(resultString, bValue);

                                    delete[] bValue;
                                    
                                    result = newStringValue(resultString);
                                    result = stringDeduplicator.addReference(result);
                                    result = tagValue(&typeString, result);

                                    delete[] resultString;

                                    break;
                                }
                                default: {
                                    char* errorMessage = new char[41];
                                    strcpy(errorMessage, "No definition of + for types string and ");
                                    strcat(errorMessage, getTagType(bTypeTag)->name);
                                    strcat(errorMessage, ".\n");
                                    runtimeError(chunk->getLine(index), errorMessage);
                                    delete[] errorMessage;
                                    return INTERPRET_RUNTIME_ERROR;
                                }
                            }
                            break;
                        }
                        case TAG_CHAR: {
                            char aValue = getChar(aDetagged);

                            switch(bTypeTag) {
                                case TAG_CHAR: {
                                    char bValue = getChar(bDetagged);
                                    result = tagValue(&typeChar, newCharValue(aValue + bValue));
                                    break;
                                }
                                case TAG_INT: {
                                    int64_t bValue = getInt(bDetagged);
                                    result = tagValue(&typeInt, newIntValue(aValue + bValue));
                                    break;
                                }
                                case TAG_FLOAT: {
                                    float bValue = getFloat(bDetagged);
                                    result = tagValue(&typeFloat, newFloatValue(aValue + bValue));
                                    break;
                                }
                                default: {
                                    char* errorMessage = new char[39];
                                    strcpy(errorMessage, "No definition of + for types char and ");
                                    strcat(errorMessage, getTagType(bTypeTag)->name);
                                    strcat(errorMessage, ".\n");
                                    runtimeError(chunk->getLine(index), errorMessage);
                                    delete[] errorMessage;
                                    return INTERPRET_RUNTIME_ERROR;
                                }
                            }
                            break;
                        }
                        case TAG_INT: {
                            int64_t aValue = getInt(aDetagged);

                            switch(bTypeTag) {
                                case TAG_CHAR: {
                                    char bValue = getChar(bDetagged);
                                    result = tagValue(&typeInt, newIntValue(aValue + bValue));
                                    break;
                                }
                                case TAG_INT: {
                                    int64_t bValue = getInt(bDetagged);
                                    result = tagValue(&typeInt, newIntValue(aValue + bValue));
                                    break;
                                }
                                case TAG_FLOAT: {
                                    float bValue = getFloat(bDetagged);
                                    result = tagValue(&typeFloat, newFloatValue(aValue + bValue));
                                    break;
                                }
                                default: {
                                    char* errorMessage = new char[38];
                                    strcpy(errorMessage, "No definition of + for types int and ");
                                    strcat(errorMessage, getTagType(bTypeTag)->name);
                                    strcat(errorMessage, ".\n");
                                    runtimeError(chunk->getLine(index), errorMessage);
                                    delete[] errorMessage;
                                    return INTERPRET_RUNTIME_ERROR;
                                }
                            }
                            break;
                        }
                        case TAG_FLOAT: {
                            float aValue = getFloat(aDetagged);

                            switch(bTypeTag) {
                                case TAG_CHAR: {
                                    char bValue = getChar(bDetagged);
                                    result = tagValue(&typeFloat, newFloatValue(aValue + bValue));
                                    break;
                                }
                                case TAG_INT: {
                                    int64_t bValue = getInt(bDetagged);
                                    result = tagValue(&typeFloat, newFloatValue(aValue + bValue));
                                    break;
                                }
                                case TAG_FLOAT: {
                                    float bValue = getFloat(bDetagged);
                                    result = tagValue(&typeFloat, newFloatValue(aValue + bValue));
                                    break;
                                }
                                default: {
                                    char* errorMessage = new char[40];
                                    strcpy(errorMessage, "No definition of + for types float and ");
                                    strcat(errorMessage, getTagType(bTypeTag)->name);
                                    strcat(errorMessage, ".\n");
                                    runtimeError(chunk->getLine(index), errorMessage);
                                    delete[] errorMessage;
                                    return INTERPRET_RUNTIME_ERROR;
                                }
                            }
                            break;
                        }
                        default: {
                            char* errorMessage = new char[30];
                            strcpy(errorMessage, "No definition of + for types ");
                            strcat(errorMessage, getTagType(aTypeTag)->name);
                            strcat(errorMessage, " and ");
                            strcat(errorMessage, getTagType(bTypeTag)->name);
                            strcat(errorMessage, ".\n");
                            runtimeError(chunk->getLine(index), errorMessage);
                            delete[] errorMessage;
                            return INTERPRET_RUNTIME_ERROR;
                        }
                    }

                    stack[stackStartSize - 2] = result;
                    break;
                }
                case OP_SUBTRACT_TAGGED: {
                    Value b = stack[stackStartSize - 1];
                    TaggedValue* taggedValueB = (TaggedValue*) b.object;
                    uint8_t bTypeTag = getTypeTag(taggedValueB->tagType);
                    Value bDetagged = detagValue(b);
                    stack.pop_back();

                    Value a = stack[stackStartSize - 2];
                    TaggedValue* taggedValueA = (TaggedValue*) a.object;
                    uint8_t aTypeTag = getTypeTag(taggedValueA->tagType);
                    Value aDetagged = detagValue(a);

                    Value result;

                    switch(aTypeTag) {
                        case TAG_CHAR: {
                            char aValue = getChar(aDetagged);

                            switch(bTypeTag) {
                                case TAG_CHAR: {
                                    char bValue = getChar(bDetagged);
                                    result = tagValue(&typeChar, newCharValue(aValue - bValue));
                                    break;
                                }
                                case TAG_INT: {
                                    int64_t bValue = getInt(bDetagged);
                                    result = tagValue(&typeInt, newIntValue(aValue - bValue));
                                    break;
                                }
                                case TAG_FLOAT: {
                                    float bValue = getFloat(bDetagged);
                                    result = tagValue(&typeFloat, newFloatValue(aValue - bValue));
                                    break;
                                }
                                default: {
                                    char* errorMessage = new char[39];
                                    strcpy(errorMessage, "No definition of - for types char and ");
                                    strcat(errorMessage, getTagType(bTypeTag)->name);
                                    strcat(errorMessage, ".\n");
                                    runtimeError(chunk->getLine(index), errorMessage);
                                    delete[] errorMessage;
                                    return INTERPRET_RUNTIME_ERROR;
                                }
                            }
                            break;
                        }
                        case TAG_INT: {
                            int64_t aValue = getInt(aDetagged);

                            switch(bTypeTag) {
                                case TAG_CHAR: {
                                    char bValue = getChar(bDetagged);
                                    result = tagValue(&typeInt, newIntValue(aValue - bValue));
                                    break;
                                }
                                case TAG_INT: {
                                    int64_t bValue = getInt(bDetagged);
                                    result = tagValue(&typeInt, newIntValue(aValue - bValue));
                                    break;
                                }
                                case TAG_FLOAT: {
                                    float bValue = getFloat(bDetagged);
                                    result = tagValue(&typeFloat, newFloatValue(aValue - bValue));
                                    break;
                                }
                                default: {
                                    char* errorMessage = new char[38];
                                    strcpy(errorMessage, "No definition of - for types int and ");
                                    strcat(errorMessage, getTagType(bTypeTag)->name);
                                    strcat(errorMessage, ".\n");
                                    runtimeError(chunk->getLine(index), errorMessage);
                                    delete[] errorMessage;
                                    return INTERPRET_RUNTIME_ERROR;
                                }
                            }
                            break;
                        }
                        case TAG_FLOAT: {
                            float aValue = getFloat(aDetagged);

                            switch(bTypeTag) {
                                case TAG_CHAR: {
                                    char bValue = getChar(bDetagged);
                                    result = tagValue(&typeFloat, newFloatValue(aValue - bValue));
                                    break;
                                }
                                case TAG_INT: {
                                    int64_t bValue = getInt(bDetagged);
                                    result = tagValue(&typeFloat, newFloatValue(aValue - bValue));
                                    break;
                                }
                                case TAG_FLOAT: {
                                    float bValue = getFloat(bDetagged);
                                    result = tagValue(&typeFloat, newFloatValue(aValue - bValue));
                                    break;
                                }
                                default: {
                                    char* errorMessage = new char[40];
                                    strcpy(errorMessage, "No definition of - for types float and ");
                                    strcat(errorMessage, getTagType(bTypeTag)->name);
                                    strcat(errorMessage, ".\n");
                                    runtimeError(chunk->getLine(index), errorMessage);
                                    delete[] errorMessage;
                                    return INTERPRET_RUNTIME_ERROR;
                                }
                            }
                            break;
                        }
                        default: {
                            char* errorMessage = new char[30];
                            strcpy(errorMessage, "No definition of - for types ");
                            strcat(errorMessage, getTagType(aTypeTag)->name);
                            strcat(errorMessage, " and ");
                            strcat(errorMessage, getTagType(bTypeTag)->name);
                            strcat(errorMessage, ".\n");
                            runtimeError(chunk->getLine(index), errorMessage);
                            delete[] errorMessage;
                            return INTERPRET_RUNTIME_ERROR;
                        }
                    }

                    stack[stackStartSize - 2] = result;
                    break;
                }
                case OP_MULTIPLY_INT: {
                    Value b = stack[stackStartSize - 1];
                    stack.pop_back();
                    Value a = stack[stackStartSize - 2];
                    stack[stackStartSize - 2] = newIntValue(getInt(a) * getInt(b));
                    break;
                }
                case OP_MULTIPLY_FLOAT: {
                    Value b = stack[stackStartSize - 1];
                    stack.pop_back();
                    Value a = stack[stackStartSize - 2];
                    stack[stackStartSize - 2] = newFloatValue(getFloat(a) * getFloat(b));
                    break;
                }
                case OP_MULTIPLY_TAGGED: {
                    Value b = stack[stackStartSize - 1];
                    TaggedValue* taggedValueB = (TaggedValue*) b.object;
                    uint8_t bTypeTag = getTypeTag(taggedValueB->tagType);
                    Value bDetagged = detagValue(b);
                    stack.pop_back();

                    Value a = stack[stackStartSize - 2];
                    TaggedValue* taggedValueA = (TaggedValue*) a.object;
                    uint8_t aTypeTag = getTypeTag(taggedValueA->tagType);
                    Value aDetagged = detagValue(a);

                    Value result;

                    switch(aTypeTag) {
                        case TAG_CHAR: {
                            char aValue = getChar(aDetagged);

                            switch(bTypeTag) {
                                case TAG_CHAR: {
                                    char bValue = getChar(bDetagged);
                                    result = tagValue(&typeChar, newCharValue(aValue * bValue));
                                    break;
                                }
                                case TAG_INT: {
                                    int64_t bValue = getInt(bDetagged);
                                    result = tagValue(&typeInt, newIntValue(aValue * bValue));
                                    break;
                                }
                                case TAG_FLOAT: {
                                    float bValue = getFloat(bDetagged);
                                    result = tagValue(&typeFloat, newFloatValue(aValue * bValue));
                                    break;
                                }
                                default: {
                                    char* errorMessage = new char[39];
                                    strcpy(errorMessage, "No definition of * for types char and ");
                                    strcat(errorMessage, getTagType(bTypeTag)->name);
                                    strcat(errorMessage, ".\n");
                                    runtimeError(chunk->getLine(index), errorMessage);
                                    delete[] errorMessage;
                                    return INTERPRET_RUNTIME_ERROR;
                                }
                            }
                            break;
                        }
                        case TAG_INT: {
                            int64_t aValue = getInt(aDetagged);

                            switch(bTypeTag) {
                                case TAG_CHAR: {
                                    char bValue = getChar(bDetagged);
                                    result = tagValue(&typeInt, newIntValue(aValue * bValue));
                                    break;
                                }
                                case TAG_INT: {
                                    int64_t bValue = getInt(bDetagged);
                                    result = tagValue(&typeInt, newIntValue(aValue * bValue));
                                    break;
                                }
                                case TAG_FLOAT: {
                                    float bValue = getFloat(bDetagged);
                                    result = tagValue(&typeFloat, newFloatValue(aValue * bValue));
                                    break;
                                }
                                default: {
                                    char* errorMessage = new char[38];
                                    strcpy(errorMessage, "No definition of * for types int and ");
                                    strcat(errorMessage, getTagType(bTypeTag)->name);
                                    strcat(errorMessage, ".\n");
                                    runtimeError(chunk->getLine(index), errorMessage);
                                    delete[] errorMessage;
                                    return INTERPRET_RUNTIME_ERROR;
                                }
                            }
                            break;
                        }
                        case TAG_FLOAT: {
                            float aValue = getFloat(aDetagged);

                            switch(bTypeTag) {
                                case TAG_CHAR: {
                                    char bValue = getChar(bDetagged);
                                    result = tagValue(&typeFloat, newFloatValue(aValue * bValue));
                                    break;
                                }
                                case TAG_INT: {
                                    int64_t bValue = getInt(bDetagged);
                                    result = tagValue(&typeFloat, newFloatValue(aValue * bValue));
                                    break;
                                }
                                case TAG_FLOAT: {
                                    float bValue = getFloat(bDetagged);
                                    result = tagValue(&typeFloat, newFloatValue(aValue * bValue));
                                    break;
                                }
                                default: {
                                    char* errorMessage = new char[40];
                                    strcpy(errorMessage, "No definition of * for types float and ");
                                    strcat(errorMessage, getTagType(bTypeTag)->name);
                                    strcat(errorMessage, ".\n");
                                    runtimeError(chunk->getLine(index), errorMessage);
                                    delete[] errorMessage;
                                    return INTERPRET_RUNTIME_ERROR;
                                }
                            }
                            break;
                        }
                        default: {
                            char* errorMessage = new char[30];
                            strcpy(errorMessage, "No definition of * for types ");
                            strcat(errorMessage, getTagType(aTypeTag)->name);
                            strcat(errorMessage, " and ");
                            strcat(errorMessage, getTagType(bTypeTag)->name);
                            strcat(errorMessage, ".\n");
                            runtimeError(chunk->getLine(index), errorMessage);
                            delete[] errorMessage;
                            return INTERPRET_RUNTIME_ERROR;
                        }
                    }

                    stack[stackStartSize - 2] = result;
                    break;
                }
                case OP_DIVIDE_INT: {
                    Value b = stack[stackStartSize - 1];
                    stack.pop_back();
                    Value a = stack[stackStartSize - 2];
                    stack[stackStartSize - 2] = newIntValue(getInt(a) / getInt(b));
                    break;
                }
                case OP_DIVIDE_FLOAT: {
                    Value b = stack[stackStartSize - 1];
                    stack.pop_back();
                    Value a = stack[stackStartSize - 2];
                    stack[stackStartSize - 2] = newFloatValue(getFloat(a) / getFloat(b));
                    break;
                }
                case OP_DIVIDE_TAGGED: {
                    Value b = stack[stackStartSize - 1];
                    TaggedValue* taggedValueB = (TaggedValue*) b.object;
                    uint8_t bTypeTag = getTypeTag(taggedValueB->tagType);
                    Value bDetagged = detagValue(b);
                    stack.pop_back();

                    Value a = stack[stackStartSize - 2];
                    TaggedValue* taggedValueA = (TaggedValue*) a.object;
                    uint8_t aTypeTag = getTypeTag(taggedValueA->tagType);
                    Value aDetagged = detagValue(a);

                    Value result;

                    switch(aTypeTag) {
                        case TAG_CHAR: {
                            char aValue = getChar(aDetagged);

                            switch(bTypeTag) {
                                case TAG_CHAR: {
                                    char bValue = getChar(bDetagged);
                                    result = tagValue(&typeChar, newCharValue(aValue / bValue));
                                    break;
                                }
                                case TAG_INT: {
                                    int64_t bValue = getInt(bDetagged);
                                    result = tagValue(&typeInt, newIntValue(aValue / bValue));
                                    break;
                                }
                                case TAG_FLOAT: {
                                    float bValue = getFloat(bDetagged);
                                    result = tagValue(&typeFloat, newFloatValue(aValue / bValue));
                                    break;
                                }
                                default: {
                                    char* errorMessage = new char[39];
                                    strcpy(errorMessage, "No definition of / for types char and ");
                                    strcat(errorMessage, getTagType(bTypeTag)->name);
                                    strcat(errorMessage, ".\n");
                                    runtimeError(chunk->getLine(index), errorMessage);
                                    delete[] errorMessage;
                                    return INTERPRET_RUNTIME_ERROR;
                                }
                            }
                            break;
                        }
                        case TAG_INT: {
                            int64_t aValue = getInt(aDetagged);

                            switch(bTypeTag) {
                                case TAG_CHAR: {
                                    char bValue = getChar(bDetagged);
                                    result = tagValue(&typeInt, newIntValue(aValue / bValue));
                                    break;
                                }
                                case TAG_INT: {
                                    int64_t bValue = getInt(bDetagged);
                                    result = tagValue(&typeInt, newIntValue(aValue / bValue));
                                    break;
                                }
                                case TAG_FLOAT: {
                                    float bValue = getFloat(bDetagged);
                                    result = tagValue(&typeFloat, newFloatValue(aValue / bValue));
                                    break;
                                }
                                default: {
                                    char* errorMessage = new char[38];
                                    strcpy(errorMessage, "No definition of / for types int and ");
                                    strcat(errorMessage, getTagType(bTypeTag)->name);
                                    strcat(errorMessage, ".\n");
                                    runtimeError(chunk->getLine(index), errorMessage);
                                    delete[] errorMessage;
                                    return INTERPRET_RUNTIME_ERROR;
                                }
                            }
                            break;
                        }
                        case TAG_FLOAT: {
                            float aValue = getFloat(aDetagged);

                            switch(bTypeTag) {
                                case TAG_CHAR: {
                                    char bValue = getChar(bDetagged);
                                    result = tagValue(&typeFloat, newFloatValue(aValue / bValue));
                                    break;
                                }
                                case TAG_INT: {
                                    int64_t bValue = getInt(bDetagged);
                                    result = tagValue(&typeFloat, newFloatValue(aValue / bValue));
                                    break;
                                }
                                case TAG_FLOAT: {
                                    float bValue = getFloat(bDetagged);
                                    result = tagValue(&typeFloat, newFloatValue(aValue / bValue));
                                    break;
                                }
                                default: {
                                    char* errorMessage = new char[40];
                                    strcpy(errorMessage, "No definition of / for types float and ");
                                    strcat(errorMessage, getTagType(bTypeTag)->name);
                                    strcat(errorMessage, ".\n");
                                    runtimeError(chunk->getLine(index), errorMessage);
                                    delete[] errorMessage;
                                    return INTERPRET_RUNTIME_ERROR;
                                }
                            }
                            break;
                        }
                        default: {
                            char* errorMessage = new char[30];
                            strcpy(errorMessage, "No definition of / for types ");
                            strcat(errorMessage, getTagType(aTypeTag)->name);
                            strcat(errorMessage, " and ");
                            strcat(errorMessage, getTagType(bTypeTag)->name);
                            strcat(errorMessage, ".\n");
                            runtimeError(chunk->getLine(index), errorMessage);
                            delete[] errorMessage;
                            return INTERPRET_RUNTIME_ERROR;
                        }
                    }

                    stack[stackStartSize - 2] = result;
                    break;
                }
                case OP_EXPONENTIATE_INT: {
                    Value b = stack[stackStartSize - 1];
                    stack.pop_back();
                    Value a = stack[stackStartSize - 2];
                    stack[stackStartSize - 2] = newIntValue(pow(getInt(a), getInt(b)));
                    break;
                }
                case OP_EXPONENTIATE_FLOAT: {
                    Value b = stack[stackStartSize - 1];
                    stack.pop_back();
                    Value a = stack[stackStartSize - 2];
                    stack[stackStartSize - 2] = newFloatValue(pow(getFloat(a), getFloat(b)));
                    break;
                }
                case OP_EXPONENTIATE_TAGGED: {
                    Value b = stack[stackStartSize - 1];
                    TaggedValue* taggedValueB = (TaggedValue*) b.object;
                    uint8_t bTypeTag = getTypeTag(taggedValueB->tagType);
                    Value bDetagged = detagValue(b);
                    stack.pop_back();

                    Value a = stack[stackStartSize - 2];
                    TaggedValue* taggedValueA = (TaggedValue*) a.object;
                    uint8_t aTypeTag = getTypeTag(taggedValueA->tagType);
                    Value aDetagged = detagValue(a);

                    Value result;

                    switch(aTypeTag) {
                        case TAG_CHAR: {
                            char aValue = getChar(aDetagged);

                            switch(bTypeTag) {
                                case TAG_CHAR: {
                                    char bValue = getChar(bDetagged);
                                    result = tagValue(&typeChar, newCharValue(pow(aValue, bValue)));
                                    break;
                                }
                                case TAG_INT: {
                                    int64_t bValue = getInt(bDetagged);
                                    int64_t aCasted = static_cast<int64_t>(aValue);
                                    result = tagValue(&typeInt, newIntValue(pow(aCasted, bValue)));
                                    break;
                                }
                                case TAG_FLOAT: {
                                    float bValue = getFloat(bDetagged);
                                    float aCasted = static_cast<float>(aValue);
                                    result = tagValue(&typeFloat, newFloatValue(pow(aCasted, bValue)));
                                    break;
                                }
                                default: {
                                    char* errorMessage = new char[40];
                                    strcpy(errorMessage, "No definition of ** for types char and ");
                                    strcat(errorMessage, getTagType(bTypeTag)->name);
                                    strcat(errorMessage, ".\n");
                                    runtimeError(chunk->getLine(index), errorMessage);
                                    delete[] errorMessage;
                                    return INTERPRET_RUNTIME_ERROR;
                                }
                            }
                            break;
                        }
                        case TAG_INT: {
                            int64_t aValue = getInt(aDetagged);

                            switch(bTypeTag) {
                                case TAG_CHAR: {
                                    int64_t bValue = static_cast<int64_t>(getChar(bDetagged));
                                    result = tagValue(&typeInt, newIntValue(pow(aValue, bValue)));
                                    break;
                                }
                                case TAG_INT: {
                                    int64_t bValue = getInt(bDetagged);
                                    result = tagValue(&typeInt, newIntValue(pow(aValue, bValue)));
                                    break;
                                }
                                case TAG_FLOAT: {
                                    float bValue = getFloat(bDetagged);
                                    float aCasted = static_cast<float>(aValue);
                                    result = tagValue(&typeFloat, newFloatValue(pow(aCasted, bValue)));
                                    break;
                                }
                                default: {
                                    char* errorMessage = new char[39];
                                    strcpy(errorMessage, "No definition of ** for types int and ");
                                    strcat(errorMessage, getTagType(bTypeTag)->name);
                                    strcat(errorMessage, ".\n");
                                    runtimeError(chunk->getLine(index), errorMessage);
                                    delete[] errorMessage;
                                    return INTERPRET_RUNTIME_ERROR;
                                }
                            }
                            break;
                        }
                        case TAG_FLOAT: {
                            float aValue = getFloat(aDetagged);

                            switch(bTypeTag) {
                                case TAG_CHAR: {
                                    float bValue = static_cast<float>(getChar(bDetagged));
                                    result = tagValue(&typeFloat, newFloatValue(pow(aValue, bValue)));
                                    break;
                                }
                                case TAG_INT: {
                                    float bValue = static_cast<float>(getChar(bDetagged));
                                    result = tagValue(&typeFloat, newFloatValue(pow(aValue, bValue)));
                                    break;
                                }
                                case TAG_FLOAT: {
                                    float bValue = getFloat(bDetagged);
                                    result = tagValue(&typeFloat, newFloatValue(pow(aValue, bValue)));
                                    break;
                                }
                                default: {
                                    char* errorMessage = new char[41];
                                    strcpy(errorMessage, "No definition of ** for types float and ");
                                    strcat(errorMessage, getTagType(bTypeTag)->name);
                                    strcat(errorMessage, ".\n");
                                    runtimeError(chunk->getLine(index), errorMessage);
                                    delete[] errorMessage;
                                    return INTERPRET_RUNTIME_ERROR;
                                }
                            }
                            break;
                        }
                        default: {
                            char* errorMessage = new char[31];
                            strcpy(errorMessage, "No definition of ** for types ");
                            strcat(errorMessage, getTagType(aTypeTag)->name);
                            strcat(errorMessage, " and ");
                            strcat(errorMessage, getTagType(bTypeTag)->name);
                            strcat(errorMessage, ".\n");
                            runtimeError(chunk->getLine(index), errorMessage);
                            delete[] errorMessage;
                            return INTERPRET_RUNTIME_ERROR;
                        }
                    }

                    stack[stackStartSize - 2] = result;
                    break;
                }
                case OP_EQUAL_INT: {
                    Value b = stack[stackStartSize - 1];
                    stack.pop_back();
                    Value a = stack[stackStartSize - 2];
                    stack[stackStartSize - 2] = newBoolValue(getInt(a) == getInt(b));
                    break;
                }
                case OP_EQUAL_FLOAT: {
                    Value b = stack[stackStartSize - 1];
                    stack.pop_back();
                    Value a = stack[stackStartSize - 2];
                    stack[stackStartSize - 2] = newBoolValue(getFloat(a) == getFloat(b));
                    break;
                }
                case OP_EQUAL_STRING: {
                    Value b = stack[stackStartSize - 1];
                    stack.pop_back();
                    Value a = stack[stackStartSize - 2];

                    stack[stackStartSize - 2] = newBoolValue(a.object == b.object);

                    stringDeduplicator.removeReference(a, 0);
                    stringDeduplicator.removeReference(b, 0);

                    break;
                }
                case OP_EQUAL_TAGGED: {
                    Value b = stack[stackStartSize - 1];
                    TaggedValue* taggedValueB = (TaggedValue*) b.object;
                    uint8_t bTypeTag = getTypeTag(taggedValueB->tagType);
                    Value bDetagged = detagValue(b);
                    stack.pop_back();

                    Value a = stack[stackStartSize - 2];
                    TaggedValue* taggedValueA = (TaggedValue*) a.object;
                    uint8_t aTypeTag = getTypeTag(taggedValueA->tagType);
                    Value aDetagged = detagValue(a);

                    bool result;

                    switch(aTypeTag) {
                        TAG_STRING: {
                            stringDeduplicator.removeReference(aDetagged, 0);

                            if(bTypeTag == TAG_STRING) {
                                result = a.object == b.object;
                                stringDeduplicator.removeReference(bDetagged, 0);
                            }
                            else {
                                result = false;
                            }

                            break;
                        }
                        TAG_BOOL: {
                            if(bTypeTag == TAG_BOOL) {
                                result = getBool(aDetagged) == getBool(bDetagged);
                            }
                            else {
                                result = false;
                            }
                            
                            break;
                        }
                        TAG_CHAR: {
                            char aChar = getChar(aDetagged);

                            switch(bTypeTag) {
                                case TAG_CHAR: {
                                    result = aChar == getChar(bDetagged);
                                    break;
                                }
                                case TAG_INT: {
                                    result = static_cast<int64_t>(aChar) == getInt(bDetagged);
                                    break;
                                }
                                case TAG_FLOAT: {
                                    result = static_cast<float>(aChar) == getFloat(bDetagged);
                                    break;
                                }
                                default: {
                                    result = false;
                                    break;
                                }
                            }
                            
                            break;
                        }
                        TAG_INT: {
                            int64_t aInt = getInt(aDetagged);

                            switch(bTypeTag) {
                                case TAG_CHAR: {
                                    result = aInt == static_cast<int64_t>(getChar(bDetagged));
                                    break;
                                }
                                case TAG_INT: {
                                    result = aInt == getInt(bDetagged);
                                    break;
                                }
                                case TAG_FLOAT: {
                                    result = static_cast<float>(aInt) == getFloat(bDetagged);
                                    break;
                                }
                                default: {
                                    result = false;
                                    break;
                                }
                            }
                            
                            break;
                        }
                        TAG_FLOAT: {
                            float aFloat = getFloat(aDetagged);

                            switch(bTypeTag) {
                                case TAG_CHAR: {
                                    result = aFloat == static_cast<float>(getChar(bDetagged));
                                    break;
                                }
                                case TAG_INT: {
                                    result = aFloat == static_cast<float>(getInt(bDetagged));
                                    break;
                                }
                                case TAG_FLOAT: {
                                    result = aFloat == getFloat(bDetagged);
                                    break;
                                }
                                default: {
                                    result = false;
                                    break;
                                }
                            }
                            
                            break;
                        }
                        default: {
                            result = false;
                            break;
                        }
                    }

                    stack[stackStartSize - 2] = newBoolValue(result);
                    break;
                }
                case OP_LESS_INT: {
                    Value b = stack[stackStartSize - 1];
                    stack.pop_back();
                    Value a = stack[stackStartSize - 2];
                    stack[stackStartSize - 2] = newBoolValue(getInt(a) < getInt(b));
                    break;
                }
                case OP_LESS_FLOAT: {
                    Value b = stack[stackStartSize - 1];
                    stack.pop_back();
                    Value a = stack[stackStartSize - 2];
                    stack[stackStartSize - 2] = newBoolValue(getFloat(a) < getFloat(b));
                    break;
                }
                case OP_LESS_TAGGED: {
                    Value b = stack[stackStartSize - 1];
                    TaggedValue* taggedValueB = (TaggedValue*) b.object;
                    uint8_t bTypeTag = getTypeTag(taggedValueB->tagType);
                    Value bDetagged = detagValue(b);
                    stack.pop_back();

                    Value a = stack[stackStartSize - 2];
                    TaggedValue* taggedValueA = (TaggedValue*) a.object;
                    uint8_t aTypeTag = getTypeTag(taggedValueA->tagType);
                    Value aDetagged = detagValue(a);

                    bool result;

                    switch(aTypeTag) {
                        case TAG_CHAR: {
                            char aChar = getChar(aDetagged);

                            switch(bTypeTag) {
                                case TAG_CHAR: {
                                    result = aChar < getChar(bDetagged);
                                    break;
                                }
                                case TAG_INT: {
                                    result = static_cast<int64_t>(aChar) < getInt(bDetagged);
                                    break;
                                }
                                case TAG_FLOAT: {
                                    result = static_cast<float>(aChar) < getFloat(bDetagged);
                                    break;
                                }
                                default: {
                                    char* errorMessage = new char[39];
                                    strcpy(errorMessage, "No definition of < for types char and ");
                                    strcat(errorMessage, getTagType(bTypeTag)->name);
                                    strcat(errorMessage, ".\n");
                                    runtimeError(chunk->getLine(index), errorMessage);
                                    delete[] errorMessage;
                                    return INTERPRET_RUNTIME_ERROR;
                                }
                            }
                            
                            break;
                        }
                        case TAG_INT: {
                            int64_t aInt = getInt(aDetagged);

                            switch(bTypeTag) {
                                case TAG_CHAR: {
                                    result = aInt < static_cast<int64_t>(getChar(bDetagged));
                                    break;
                                }
                                case TAG_INT: {
                                    result = aInt < getInt(bDetagged);
                                    break;
                                }
                                case TAG_FLOAT: {
                                    result = static_cast<float>(aInt) < getFloat(bDetagged);
                                    break;
                                }
                                default: {
                                    char* errorMessage = new char[38];
                                    strcpy(errorMessage, "No definition of < for types int and ");
                                    strcat(errorMessage, getTagType(bTypeTag)->name);
                                    strcat(errorMessage, ".\n");
                                    runtimeError(chunk->getLine(index), errorMessage);
                                    delete[] errorMessage;
                                    return INTERPRET_RUNTIME_ERROR;
                                }
                            }
                            
                            break;
                        }
                        case TAG_FLOAT: {
                            float aFloat = getFloat(aDetagged);

                            switch(bTypeTag) {
                                case TAG_CHAR: {
                                    result = aFloat < static_cast<float>(getChar(bDetagged));
                                    break;
                                }
                                case TAG_INT: {
                                    result = aFloat < static_cast<float>(getInt(bDetagged));
                                    break;
                                }
                                case TAG_FLOAT: {
                                    result = aFloat < getFloat(bDetagged);
                                    break;
                                }
                                default: {
                                    char* errorMessage = new char[40];
                                    strcpy(errorMessage, "No definition of < for types float and ");
                                    strcat(errorMessage, getTagType(bTypeTag)->name);
                                    strcat(errorMessage, ".\n");
                                    runtimeError(chunk->getLine(index), errorMessage);
                                    delete[] errorMessage;
                                    return INTERPRET_RUNTIME_ERROR;
                                }
                            }
                            
                            break;
                        }
                        default: {
                            char* errorMessage = new char[30];
                            strcpy(errorMessage, "No definition of < for types ");
                            strcat(errorMessage, getTagType(aTypeTag)->name);
                            strcat(errorMessage, " and ");
                            strcat(errorMessage, getTagType(bTypeTag)->name);
                            strcat(errorMessage, ".\n");
                            runtimeError(chunk->getLine(index), errorMessage);
                            delete[] errorMessage;
                            return INTERPRET_RUNTIME_ERROR;
                        }
                    }

                    stack[stackStartSize - 2] = newBoolValue(result);
                    break;
                }
                case OP_GREATER_INT: {
                    Value b = stack[stackStartSize - 1];
                    stack.pop_back();
                    Value a = stack[stackStartSize - 2];
                    stack[stackStartSize - 2] = newBoolValue(getInt(a) > getInt(b));
                    break;
                }
                case OP_GREATER_FLOAT: {
                    Value b = stack[stackStartSize - 1];
                    stack.pop_back();
                    Value a = stack[stackStartSize - 2];
                    stack[stackStartSize - 2] = newBoolValue(getFloat(a) > getFloat(b));
                    break;
                }
                case OP_GREATER_TAGGED: {
                    Value b = stack[stackStartSize - 1];
                    TaggedValue* taggedValueB = (TaggedValue*) b.object;
                    uint8_t bTypeTag = getTypeTag(taggedValueB->tagType);
                    Value bDetagged = detagValue(b);
                    stack.pop_back();

                    Value a = stack[stackStartSize - 2];
                    TaggedValue* taggedValueA = (TaggedValue*) a.object;
                    uint8_t aTypeTag = getTypeTag(taggedValueA->tagType);
                    Value aDetagged = detagValue(a);

                    bool result;

                    switch(aTypeTag) {
                        case TAG_CHAR: {
                            char aChar = getChar(aDetagged);

                            switch(bTypeTag) {
                                case TAG_CHAR: {
                                    result = aChar > getChar(bDetagged);
                                    break;
                                }
                                case TAG_INT: {
                                    result = static_cast<int64_t>(aChar) > getInt(bDetagged);
                                    break;
                                }
                                case TAG_FLOAT: {
                                    result = static_cast<float>(aChar) > getFloat(bDetagged);
                                    break;
                                }
                                default: {
                                    char* errorMessage = new char[39];
                                    strcpy(errorMessage, "No definition of > for types char and ");
                                    strcat(errorMessage, getTagType(bTypeTag)->name);
                                    strcat(errorMessage, ".\n");
                                    runtimeError(chunk->getLine(index), errorMessage);
                                    delete[] errorMessage;
                                    return INTERPRET_RUNTIME_ERROR;
                                }
                            }
                            
                            break;
                        }
                        case TAG_INT: {
                            int64_t aInt = getInt(aDetagged);

                            switch(bTypeTag) {
                                case TAG_CHAR: {
                                    result = aInt > static_cast<int64_t>(getChar(bDetagged));
                                    break;
                                }
                                case TAG_INT: {
                                    result = aInt > getInt(bDetagged);
                                    break;
                                }
                                case TAG_FLOAT: {
                                    result = static_cast<float>(aInt) > getFloat(bDetagged);
                                    break;
                                }
                                default: {
                                    char* errorMessage = new char[38];
                                    strcpy(errorMessage, "No definition of > for types int and ");
                                    strcat(errorMessage, getTagType(bTypeTag)->name);
                                    strcat(errorMessage, ".\n");
                                    runtimeError(chunk->getLine(index), errorMessage);
                                    delete[] errorMessage;
                                    return INTERPRET_RUNTIME_ERROR;
                                }
                            }
                            
                            break;
                        }
                        case TAG_FLOAT: {
                            float aFloat = getFloat(aDetagged);

                            switch(bTypeTag) {
                                case TAG_CHAR: {
                                    result = aFloat > static_cast<float>(getChar(bDetagged));
                                    break;
                                }
                                case TAG_INT: {
                                    result = aFloat > static_cast<float>(getInt(bDetagged));
                                    break;
                                }
                                case TAG_FLOAT: {
                                    result = aFloat > getFloat(bDetagged);
                                    break;
                                }
                                default: {
                                    char* errorMessage = new char[40];
                                    strcpy(errorMessage, "No definition of > for types float and ");
                                    strcat(errorMessage, getTagType(bTypeTag)->name);
                                    strcat(errorMessage, ".\n");
                                    runtimeError(chunk->getLine(index), errorMessage);
                                    delete[] errorMessage;
                                    return INTERPRET_RUNTIME_ERROR;
                                }
                            }
                            
                            break;
                        }
                        default: {
                            char* errorMessage = new char[30];
                            strcpy(errorMessage, "No definition of > for types ");
                            strcat(errorMessage, getTagType(aTypeTag)->name);
                            strcat(errorMessage, " and ");
                            strcat(errorMessage, getTagType(bTypeTag)->name);
                            strcat(errorMessage, ".\n");
                            runtimeError(chunk->getLine(index), errorMessage);
                            delete[] errorMessage;
                            return INTERPRET_RUNTIME_ERROR;
                        }
                    }

                    stack[stackStartSize - 2] = newBoolValue(result);
                    break;
                }
                case OP_AND_INT: {
                    Value b = stack[stackStartSize - 1];
                    stack.pop_back();
                    Value a = stack[stackStartSize - 2];
                    stack[stackStartSize - 2] = newIntValue(getInt(a) & getInt(b));
                    break;
                }
                case OP_AND_TAGGED: {
                    Value b = stack[stackStartSize - 1];
                    TaggedValue* taggedValueB = (TaggedValue*) b.object;
                    uint8_t bTypeTag = getTypeTag(taggedValueB->tagType);
                    Value bDetagged = detagValue(b);
                    stack.pop_back();

                    Value a = stack[stackStartSize - 2];
                    TaggedValue* taggedValueA = (TaggedValue*) a.object;
                    uint8_t aTypeTag = getTypeTag(taggedValueA->tagType);
                    Value aDetagged = detagValue(a);

                    Value result;

                    switch(aTypeTag) {
                        case TAG_CHAR: {
                            char aValue = getChar(aDetagged);

                            switch(bTypeTag) {
                                case TAG_CHAR: {
                                    char bValue = getChar(bDetagged);
                                    result = tagValue(&typeChar, newCharValue(aValue & bValue));
                                    break;
                                }
                                case TAG_INT: {
                                    int64_t bValue = getInt(bDetagged);
                                    result = tagValue(&typeInt, newIntValue(aValue & bValue));
                                    break;
                                }
                                default: {
                                    char* errorMessage = new char[39];
                                    strcpy(errorMessage, "No definition of & for types char and ");
                                    strcat(errorMessage, getTagType(bTypeTag)->name);
                                    strcat(errorMessage, ".\n");
                                    runtimeError(chunk->getLine(index), errorMessage);
                                    delete[] errorMessage;
                                    return INTERPRET_RUNTIME_ERROR;
                                }
                            }
                            break;
                        }
                        case TAG_INT: {
                            int64_t aValue = getInt(aDetagged);

                            switch(bTypeTag) {
                                case TAG_CHAR: {
                                    char bValue = getChar(bDetagged);
                                    result = tagValue(&typeInt, newIntValue(aValue & bValue));
                                    break;
                                }
                                case TAG_INT: {
                                    int64_t bValue = getInt(bDetagged);
                                    result = tagValue(&typeInt, newIntValue(aValue & bValue));
                                    break;
                                }
                                default: {
                                    char* errorMessage = new char[38];
                                    strcpy(errorMessage, "No definition of & for types int and ");
                                    strcat(errorMessage, getTagType(bTypeTag)->name);
                                    strcat(errorMessage, ".\n");
                                    runtimeError(chunk->getLine(index), errorMessage);
                                    delete[] errorMessage;
                                    return INTERPRET_RUNTIME_ERROR;
                                }
                            }
                            break;
                        }
                        default: {
                            char* errorMessage = new char[30];
                            strcpy(errorMessage, "No definition of & for types ");
                            strcat(errorMessage, getTagType(aTypeTag)->name);
                            strcat(errorMessage, " and ");
                            strcat(errorMessage, getTagType(bTypeTag)->name);
                            strcat(errorMessage, ".\n");
                            runtimeError(chunk->getLine(index), errorMessage);
                            delete[] errorMessage;
                            return INTERPRET_RUNTIME_ERROR;
                        }
                    }

                    stack[stackStartSize - 2] = result;
                    break;
                }
                case OP_OR_INT: {
                    Value b = stack[stackStartSize - 1];
                    stack.pop_back();
                    Value a = stack[stackStartSize - 2];
                    stack[stackStartSize - 2] = newIntValue(getInt(a) | getInt(b));
                    break;
                }
                case OP_OR_TAGGED: {
                    Value b = stack[stackStartSize - 1];
                    TaggedValue* taggedValueB = (TaggedValue*) b.object;
                    uint8_t bTypeTag = getTypeTag(taggedValueB->tagType);
                    Value bDetagged = detagValue(b);
                    stack.pop_back();

                    Value a = stack[stackStartSize - 2];
                    TaggedValue* taggedValueA = (TaggedValue*) a.object;
                    uint8_t aTypeTag = getTypeTag(taggedValueA->tagType);
                    Value aDetagged = detagValue(a);

                    Value result;

                    switch(aTypeTag) {
                        case TAG_CHAR: {
                            char aValue = getChar(aDetagged);

                            switch(bTypeTag) {
                                case TAG_CHAR: {
                                    char bValue = getChar(bDetagged);
                                    result = tagValue(&typeChar, newCharValue(aValue | bValue));
                                    break;
                                }
                                case TAG_INT: {
                                    int64_t bValue = getInt(bDetagged);
                                    result = tagValue(&typeInt, newIntValue(aValue | bValue));
                                    break;
                                }
                                default: {
                                    char* errorMessage = new char[39];
                                    strcpy(errorMessage, "No definition of | for types char and ");
                                    strcat(errorMessage, getTagType(bTypeTag)->name);
                                    strcat(errorMessage, ".\n");
                                    runtimeError(chunk->getLine(index), errorMessage);
                                    delete[] errorMessage;
                                    return INTERPRET_RUNTIME_ERROR;
                                }
                            }
                            break;
                        }
                        case TAG_INT: {
                            int64_t aValue = getInt(aDetagged);

                            switch(bTypeTag) {
                                case TAG_CHAR: {
                                    char bValue = getChar(bDetagged);
                                    result = tagValue(&typeInt, newIntValue(aValue | bValue));
                                    break;
                                }
                                case TAG_INT: {
                                    int64_t bValue = getInt(bDetagged);
                                    result = tagValue(&typeInt, newIntValue(aValue | bValue));
                                    break;
                                }
                                default: {
                                    char* errorMessage = new char[38];
                                    strcpy(errorMessage, "No definition of | for types int and ");
                                    strcat(errorMessage, getTagType(bTypeTag)->name);
                                    strcat(errorMessage, ".\n");
                                    runtimeError(chunk->getLine(index), errorMessage);
                                    delete[] errorMessage;
                                    return INTERPRET_RUNTIME_ERROR;
                                }
                            }
                            break;
                        }
                        default: {
                            char* errorMessage = new char[30];
                            strcpy(errorMessage, "No definition of | for types ");
                            strcat(errorMessage, getTagType(aTypeTag)->name);
                            strcat(errorMessage, " and ");
                            strcat(errorMessage, getTagType(bTypeTag)->name);
                            strcat(errorMessage, ".\n");
                            runtimeError(chunk->getLine(index), errorMessage);
                            delete[] errorMessage;
                            return INTERPRET_RUNTIME_ERROR;
                        }
                    }

                    stack[stackStartSize - 2] = result;
                    break;
                }
                case OP_XOR_INT: {
                    Value b = stack[stackStartSize - 1];
                    stack.pop_back();
                    Value a = stack[stackStartSize - 2];
                    stack[stackStartSize - 2] = newIntValue(getInt(a) ^ getInt(b));
                    break;
                }
                case OP_XOR_TAGGED: {
                    Value b = stack[stackStartSize - 1];
                    TaggedValue* taggedValueB = (TaggedValue*) b.object;
                    uint8_t bTypeTag = getTypeTag(taggedValueB->tagType);
                    Value bDetagged = detagValue(b);
                    stack.pop_back();

                    Value a = stack[stackStartSize - 2];
                    TaggedValue* taggedValueA = (TaggedValue*) a.object;
                    uint8_t aTypeTag = getTypeTag(taggedValueA->tagType);
                    Value aDetagged = detagValue(a);

                    Value result;

                    switch(aTypeTag) {
                        case TAG_CHAR: {
                            char aValue = getChar(aDetagged);

                            switch(bTypeTag) {
                                case TAG_CHAR: {
                                    char bValue = getChar(bDetagged);
                                    result = tagValue(&typeChar, newCharValue(aValue ^ bValue));
                                    break;
                                }
                                case TAG_INT: {
                                    int64_t bValue = getInt(bDetagged);
                                    result = tagValue(&typeInt, newIntValue(aValue ^ bValue));
                                    break;
                                }
                                default: {
                                    char* errorMessage = new char[39];
                                    strcpy(errorMessage, "No definition of ^ for types char and ");
                                    strcat(errorMessage, getTagType(bTypeTag)->name);
                                    strcat(errorMessage, ".\n");
                                    runtimeError(chunk->getLine(index), errorMessage);
                                    delete[] errorMessage;
                                    return INTERPRET_RUNTIME_ERROR;
                                }
                            }
                            break;
                        }
                        case TAG_INT: {
                            int64_t aValue = getInt(aDetagged);

                            switch(bTypeTag) {
                                case TAG_CHAR: {
                                    char bValue = getChar(bDetagged);
                                    result = tagValue(&typeInt, newIntValue(aValue ^ bValue));
                                    break;
                                }
                                case TAG_INT: {
                                    int64_t bValue = getInt(bDetagged);
                                    result = tagValue(&typeInt, newIntValue(aValue ^ bValue));
                                    break;
                                }
                                default: {
                                    char* errorMessage = new char[38];
                                    strcpy(errorMessage, "No definition of ^ for types int and ");
                                    strcat(errorMessage, getTagType(bTypeTag)->name);
                                    strcat(errorMessage, ".\n");
                                    runtimeError(chunk->getLine(index), errorMessage);
                                    delete[] errorMessage;
                                    return INTERPRET_RUNTIME_ERROR;
                                }
                            }
                            break;
                        }
                        default: {
                            char* errorMessage = new char[30];
                            strcpy(errorMessage, "No definition of ^ for types ");
                            strcat(errorMessage, getTagType(aTypeTag)->name);
                            strcat(errorMessage, " and ");
                            strcat(errorMessage, getTagType(bTypeTag)->name);
                            strcat(errorMessage, ".\n");
                            runtimeError(chunk->getLine(index), errorMessage);
                            delete[] errorMessage;
                            return INTERPRET_RUNTIME_ERROR;
                        }
                    }

                    stack[stackStartSize - 2] = result;
                    break;
                }
                case OP_LEFT_SHIFT_INT: {
                    Value b = stack[stackStartSize - 1];
                    stack.pop_back();
                    Value a = stack[stackStartSize - 2];
                    stack[stackStartSize - 2] = newIntValue(getInt(a) << getInt(b));
                    break;
                }
                case OP_LEFT_SHIFT_TAGGED: {
                    Value b = stack[stackStartSize - 1];
                    TaggedValue* taggedValueB = (TaggedValue*) b.object;
                    uint8_t bTypeTag = getTypeTag(taggedValueB->tagType);
                    Value bDetagged = detagValue(b);
                    stack.pop_back();

                    Value a = stack[stackStartSize - 2];
                    TaggedValue* taggedValueA = (TaggedValue*) a.object;
                    uint8_t aTypeTag = getTypeTag(taggedValueA->tagType);
                    Value aDetagged = detagValue(a);

                    Value result;

                    switch(aTypeTag) {
                        case TAG_CHAR: {
                            char aValue = getChar(aDetagged);

                            switch(bTypeTag) {
                                case TAG_CHAR: {
                                    char bValue = getChar(bDetagged);
                                    result = tagValue(&typeChar, newCharValue(aValue << bValue));
                                    break;
                                }
                                case TAG_INT: {
                                    int64_t bValue = getInt(bDetagged);
                                    result = tagValue(&typeInt, newIntValue(aValue << bValue));
                                    break;
                                }
                                default: {
                                    char* errorMessage = new char[40];
                                    strcpy(errorMessage, "No definition of << for types char and ");
                                    strcat(errorMessage, getTagType(bTypeTag)->name);
                                    strcat(errorMessage, ".\n");
                                    runtimeError(chunk->getLine(index), errorMessage);
                                    delete[] errorMessage;
                                    return INTERPRET_RUNTIME_ERROR;
                                }
                            }
                            break;
                        }
                        case TAG_INT: {
                            int64_t aValue = getInt(aDetagged);

                            switch(bTypeTag) {
                                case TAG_CHAR: {
                                    char bValue = getChar(bDetagged);
                                    result = tagValue(&typeInt, newIntValue(aValue << bValue));
                                    break;
                                }
                                case TAG_INT: {
                                    int64_t bValue = getInt(bDetagged);
                                    result = tagValue(&typeInt, newIntValue(aValue << bValue));
                                    break;
                                }
                                default: {
                                    char* errorMessage = new char[39];
                                    strcpy(errorMessage, "No definition of << for types int and ");
                                    strcat(errorMessage, getTagType(bTypeTag)->name);
                                    strcat(errorMessage, ".\n");
                                    runtimeError(chunk->getLine(index), errorMessage);
                                    delete[] errorMessage;
                                    return INTERPRET_RUNTIME_ERROR;
                                }
                            }
                            break;
                        }
                        default: {
                            char* errorMessage = new char[31];
                            strcpy(errorMessage, "No definition of << for types ");
                            strcat(errorMessage, getTagType(aTypeTag)->name);
                            strcat(errorMessage, " and ");
                            strcat(errorMessage, getTagType(bTypeTag)->name);
                            strcat(errorMessage, ".\n");
                            runtimeError(chunk->getLine(index), errorMessage);
                            delete[] errorMessage;
                            return INTERPRET_RUNTIME_ERROR;
                        }
                    }

                    stack[stackStartSize - 2] = result;
                    break;
                }
                case OP_RIGHT_SHIFT_INT: {
                    Value b = stack[stackStartSize - 1];
                    stack.pop_back();
                    Value a = stack[stackStartSize - 2];
                    stack[stackStartSize - 2] = newIntValue(getInt(a) >> getInt(b));
                    break;
                }
                case OP_RIGHT_SHIFT_TAGGED: {
                    Value b = stack[stackStartSize - 1];
                    TaggedValue* taggedValueB = (TaggedValue*) b.object;
                    uint8_t bTypeTag = getTypeTag(taggedValueB->tagType);
                    Value bDetagged = detagValue(b);
                    stack.pop_back();

                    Value a = stack[stackStartSize - 2];
                    TaggedValue* taggedValueA = (TaggedValue*) a.object;
                    uint8_t aTypeTag = getTypeTag(taggedValueA->tagType);
                    Value aDetagged = detagValue(a);

                    Value result;

                    switch(aTypeTag) {
                        case TAG_CHAR: {
                            char aValue = getChar(aDetagged);

                            switch(bTypeTag) {
                                case TAG_CHAR: {
                                    char bValue = getChar(bDetagged);
                                    result = tagValue(&typeChar, newCharValue(aValue >> bValue));
                                    break;
                                }
                                case TAG_INT: {
                                    int64_t bValue = getInt(bDetagged);
                                    result = tagValue(&typeInt, newIntValue(aValue >> bValue));
                                    break;
                                }
                                default: {
                                    char* errorMessage = new char[40];
                                    strcpy(errorMessage, "No definition of >> for types char and ");
                                    strcat(errorMessage, getTagType(bTypeTag)->name);
                                    strcat(errorMessage, ".\n");
                                    runtimeError(chunk->getLine(index), errorMessage);
                                    delete[] errorMessage;
                                    return INTERPRET_RUNTIME_ERROR;
                                }
                            }
                            break;
                        }
                        case TAG_INT: {
                            int64_t aValue = getInt(aDetagged);

                            switch(bTypeTag) {
                                case TAG_CHAR: {
                                    char bValue = getChar(bDetagged);
                                    result = tagValue(&typeInt, newIntValue(aValue >> bValue));
                                    break;
                                }
                                case TAG_INT: {
                                    int64_t bValue = getInt(bDetagged);
                                    result = tagValue(&typeInt, newIntValue(aValue >> bValue));
                                    break;
                                }
                                default: {
                                    char* errorMessage = new char[39];
                                    strcpy(errorMessage, "No definition of >> for types int and ");
                                    strcat(errorMessage, getTagType(bTypeTag)->name);
                                    strcat(errorMessage, ".\n");
                                    runtimeError(chunk->getLine(index), errorMessage);
                                    delete[] errorMessage;
                                    return INTERPRET_RUNTIME_ERROR;
                                }
                            }
                            break;
                        }
                        default: {
                            char* errorMessage = new char[31];
                            strcpy(errorMessage, "No definition of >> for types ");
                            strcat(errorMessage, getTagType(aTypeTag)->name);
                            strcat(errorMessage, " and ");
                            strcat(errorMessage, getTagType(bTypeTag)->name);
                            strcat(errorMessage, ".\n");
                            runtimeError(chunk->getLine(index), errorMessage);
                            delete[] errorMessage;
                            return INTERPRET_RUNTIME_ERROR;
                        }
                    }

                    stack[stackStartSize - 2] = result;
                    break;
                }
                case OP_MARK_OBJECT_STACK_SLOT: {
                    addObjectStackAddress(stack.size() - 1);
                    break;
                }
                case OP_PRINT: {
                    char* string = getString(stack[stackStartSize - 1]);
                    stringDeduplicator.removeReference(stack[stackStartSize - 1], 0);
                    stack.pop_back();
                    
                    printf(string);
                    printf("\n");

                    delete[] string;

                    break;
                }
                case OP_DUPLICATE: {
                    stack.push_back(stack.back());
                    break;
                }
                case OP_POP: {
                    stack.pop_back();
                    if(stack.size() == getTopObjectStackAddress()) {
                        popObjectStackAddress();
                    }
                    break;
                }
                case OP_SET: {
                    int stackStartSize = stack.size();

                    Value value = stack[stackStartSize - 1];
                    Value varPos = stack[stackStartSize - 2];

                    stack.pop_back();

                    stack[getInt(varPos)] = value;

                    stack[stackStartSize - 2] = value;

                    break;
                }
                case OP_ADD_FUNC_STACK_OFFSET: {
                    stack[stackStartSize - 1] = getInt(stack[stackStartSize - 1]) + funcStackOffset;
                    break;
                }
                case OP_GET_IN_PLACE: {
                    int stackStartSize = stack.size();

                    Value varPos = stack[stackStartSize - 1];

                    stack[stackStartSize - 1] = stack[getInt(varPos)];

                    break;
                }
                case OP_GET_OBJECT: {
                    Value varPos = stack[stackStartSize - 1];
                    
                    stack[stackStartSize - 1] = stack[varPos.i];

                    addObjectStackAddress(stackStartSize - 1);

                    break;
                }
                case OP_CALL: {
                    Callable* callable = (Callable*) stack[stackStartSize - 1].object;
                    if(callable->name != nullptr) {
                        printf("Running callable %s\n", getString(Value(callable->name)));
                    }
                    else {
                        printf("Running lambda\n");
                    }
                    stack.pop_back();

                    if(callable->callableType == WOLF_CALLABLE) {
                        WolfCallable* wolfCallable = (WolfCallable*) callable;

                        size_t oldIndex = index;
                        Chunk* oldChunk = chunk;
                        uint32_t oldFuncStackOffset = funcStackOffset;

                        int64_t paramCount = getInt(stack.back());
                        stack.pop_back();

                        chunk = wolfCallable->chunk;
                        index = 0;
                        funcStackOffset = stack.size() - 3 * paramCount;

                        for(int i = 0; i < wolfCallable->frozenVars.size(); i++) {
                            printf("Putting frozen var on the stack\n");
                            stack.push_back(Value(wolfCallable->frozenVars[i]));
                        }

                        run();

                        chunk = oldChunk;
                        index = oldIndex;
                        funcStackOffset = oldFuncStackOffset;
                    }
                    else {
                        NativeCallable* nativeCallable = (NativeCallable*) callable;
                        nativeCallable->definition(this);
                    }

                    break;
                }
                case OP_DUPLICATE_LAMBDA: {
                    Value lambda = stack.back();

                    printf("Got lambda\n");

                    WolfCallable* callable = (WolfCallable*) lambda.object;
                    WolfCallable* duplicateCallable = new WolfCallable(
                        callable->returnType,
                        callable->paramTypes,
                        callable->name,
                        callable->chunk,
                        callable->frozenVars,
                        callable->frozenObjectAddresses
                    );

                    // TODO: THIS SHOULD BE MARKED
                    registerObject(duplicateCallable);

                    printf("Duplicated callable\n");

                    stack[stack.size() - 1].object = duplicateCallable;

                    break;
                }
                case OP_FREEZE_TO_LAMBDA: {
                    Value varValue = stack.back();
                    stack.pop_back();
                    Value varName = stack.back();
                    stack.pop_back();
                    Value varTypeAndDepth = stack.back();
                    stack.pop_back();
                    Value lambda = stack.back();

                    Type* varType = getTagType(varTypeAndDepth.i & 255);

                    varTypeAndDepth.i = (varTypeAndDepth.i & 255) | (1 << 8);

                    WolfCallable* callable = (WolfCallable*) lambda.object;

                    printf("Chunk size: %d\n", callable->chunk->code.size());

                    printf("Frozen var count: %d\n", callable->frozenVars.size());

                    callable->frozenVars.push_back(varTypeAndDepth.i);
                    callable->frozenObjectAddresses.push_back(callable->frozenVars.size());
                    callable->frozenVars.push_back(varName.i);
                    if(!varType->inPlace) {
                        callable->frozenObjectAddresses.push_back(callable->frozenVars.size());;
                    }
                    callable->frozenVars.push_back(varValue.i);

                    // Name is always an object
                    callable->frozenObjectAddresses.push_back(callable->frozenVars.size() - 2);
                    if(!varType->inPlace) {
                        // Value is an object IFF it's type is an object type
                        callable->frozenObjectAddresses.push_back(callable->frozenVars.size() - 1);
                    }

                    stack[stack.size() - 1] = lambda;

                    break;
                }
                case OP_END_BLOCK: {
                    uint8_t depth = readByte();

                    endBlock(depth);

                    break;
                }
                case OP_GOTO_COND: {
                    Value cond = stack[stackStartSize - 1];
                    stack.pop_back();

                    vector<uint8_t> successAddressBytes = {};
                    successAddressBytes.push_back(readByte());
                    successAddressBytes.push_back(readByte());
                    successAddressBytes.push_back(readByte());
                    successAddressBytes.push_back(readByte());
                    uint32_t successAddress = getBytesAsInt(successAddressBytes);

                    vector<uint8_t> failureAddressBytes = {};
                    failureAddressBytes.push_back(readByte());
                    failureAddressBytes.push_back(readByte());
                    failureAddressBytes.push_back(readByte());
                    failureAddressBytes.push_back(readByte());
                    uint32_t failureAddress = getBytesAsInt(failureAddressBytes);

                    if(getBool(cond)) {
                        index = successAddress;
                    }
                    else {
                        index = failureAddress;
                    }

                    break;
                }
                case OP_GOTO_NO_COND: {
                    vector<uint8_t> addressBytes = {};
                    addressBytes.push_back(readByte());
                    addressBytes.push_back(readByte());
                    addressBytes.push_back(readByte());
                    addressBytes.push_back(readByte());
                    uint32_t address = getBytesAsInt(addressBytes);

                    index = address;

                    break;
                }
                case OP_CONVERT_STATIC: {
                    uint8_t oldTag = readByte();
                    uint8_t newTag = readByte();
                    
                    stack[stackStartSize - 1] = convertType(oldTag, newTag, stack[stackStartSize - 1],
                            true, stringDeduplicator);
                    break;
                }
                case OP_DETAG_AS: {
                    uint8_t newTag = readByte();

                    uint8_t oldTag = getTypeTag(((TaggedValue*) stack[stackStartSize - 1].object)->tagType);
                    Value detagged = detagValue(stack[stackStartSize - 1]);

                    printf("Detagged\n");

                    stack[stackStartSize - 1] = convertType(oldTag, newTag, detagged,
                            true, stringDeduplicator);
                    break;
                }
                case OP_TAG: {
                    uint8_t tag = readByte();

                    stack[stackStartSize - 1] = tagValue(getTagType(tag), stack[stackStartSize - 1]);
                    break;
                }
            }
        }
    }

    uint8_t readByte() {
        return chunk->code[index++];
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
        stringDeduplicator.free();
        chunk->free();
        delete chunk;
        chunk = nullptr;
        index = 0;
        while(!stack.empty()) {
            stack.pop_back();
        }
    }
};

VM& getVM();
InterpretResult run(const char* source);

void nativeCos(VM* vm);
void nativeSin(VM* vm);
void nativeTan(VM* vm);
void nativeArccos(VM* vm);
void nativeArcsin(VM* vm);
void nativeArctan(VM* vm);

#endif