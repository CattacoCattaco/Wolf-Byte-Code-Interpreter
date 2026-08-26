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
    vector<Callable*> callStack;
    uint32_t funcStackOffset = 0;
    StringDeduplicator stringDeduplicator;

    VM() {
        chunk = nullptr;
        index = 0;
        stack = {};
        callStack = {};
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

    void setSlot(int64_t offsetFromTop, Value value, bool mayBeObject, bool isObjectNow) {
        int64_t stackAddress = stack.size() - 1 - offsetFromTop;
        
        stack[stackAddress] = value;

        if(mayBeObject) {
            if(isObjectNow) {
                bool foundAddress = false;
                for(int64_t i = offsetFromTop; i > 0; i--) {
                    if(!hasObjectStackAddress(i)) continue;

                    if(getObjectStackAddress(i) == stackAddress) {
                        foundAddress = true;
                        break;
                    }
                }
                if(!foundAddress) {
                    addObjectStackAddress(stackAddress);
                    int64_t stackAddressOffset = 0;
                    while(hasObjectStackAddress(stackAddressOffset + 1)
                            && stackAddress < getObjectStackAddress(stackAddressOffset + 1)) {
                        int64_t otherAddress = getObjectStackAddress(stackAddressOffset + 1);
                        setObjectStackAddress(stackAddressOffset, otherAddress);
                        setObjectStackAddress(stackAddressOffset + 1, stackAddress);
                        stackAddressOffset++;
                    }
                }
            }
            else {
                for(int64_t i = offsetFromTop; i > 0; i++) {
                    if(!hasObjectStackAddress(i)) continue;
                    
                    if(getObjectStackAddress(i) == stackAddress) {
                        setObjectStackAddress(i, getObjectStackAddress(i - 1));
                        setObjectStackAddress(i - 1, stackAddress);
                    }
                }
                if(hasObjectStackAddress() && getObjectStackAddress() == stackAddress) {
                    popObjectStackAddress();
                }
            }
        }
        else if(isObjectNow) {
            addObjectStackAddress(stackAddress);
            int64_t stackAddressOffset = 0;
            while(hasObjectStackAddress(stackAddressOffset + 1)
                    && stackAddress < getObjectStackAddress(stackAddressOffset + 1)) {
                int64_t otherAddress = getObjectStackAddress(stackAddressOffset + 1);
                setObjectStackAddress(stackAddressOffset, otherAddress);
                setObjectStackAddress(stackAddressOffset + 1, stackAddress);
                stackAddressOffset++;
            }
        }
    }

    void popSlot(bool mayBeObject) {
        int64_t stackAddress = stack.size() - 1;

        stack.pop_back();

        if(mayBeObject) {
            if(hasObjectStackAddress() && getObjectStackAddress() == stackAddress) {
                popObjectStackAddress();
            }
        }
    }

    void endBlock(uint8_t depth) {
        int stackSize = stack.size();

        #ifdef DEBUG_PRINT_AT_END
            printf("Deleting local vars:\n");
        #endif
        while(currentVarHasDepth(stackSize, depth) && stack.size() > funcStackOffset) {
            Value value = stack[stackSize - 1];
            Value identifier = stack[stackSize - 2];
            uint8_t typeTag = getCurrentVarTypeTag(stackSize);

            char* name = getString(identifier);
            Type* type = getTagType(typeTag);

            #ifdef DEBUG_PRINT_AT_END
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
            #endif

            popSlot(true);
            popSlot(true);
            popSlot(false);
            stackSize -= 3;

            delete[] name;
        }
        #ifdef DEBUG_PRINT_AT_END
            printf("\n");
        #endif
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
                    bool hasClassInstance = readByte() != 0;

                    for(uint8_t i = depth; i > 0; i--) {
                        if(depth == 1 && hasClassInstance) {
                            popSlot(true);
                        }
                        endBlock(i);
                    }
                    
                    return INTERPRET_OK;
                }
                case OP_RETURN_VALUE: {
                    uint8_t depth = readByte();
                    bool hasClassInstance = readByte() != 0;
                    
                    if(depth == 0) {
                        return INTERPRET_OK;
                    }
                    
                    Value returnValue = stack.back();
                    bool wasObject = getObjectStackAddress() == stack.size() - 1;
                    popSlot(true);

                    for(uint8_t i = depth; i > 0; i--) {
                        if(depth == 1 && hasClassInstance) {
                            popSlot(true);
                        }
                        endBlock(i);
                    }

                    stack.push_back(returnValue);

                    if(wasObject) {
                        addObjectStackAddress(stack.size() - 1);
                    }
                    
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
                case OP_NOT_INT: {
                    Value a = stack[stackStartSize - 1];
                    setSlot(0, newIntValue(~getInt(a)), false, false);
                    break;
                }
                case OP_BIT_NOT_TAGGED: {
                    Value a = stack[stackStartSize - 1];

                    TaggedValue* taggedValueA = (TaggedValue*) a.object;

                    uint8_t typeTag = getTypeTag(taggedValueA->tagType);
                    Value detagged = detagValue(a);
                    switch(typeTag) {
                        case TAG_CHAR: {
                            setSlot(0, tagValue(&typeChar, newCharValue(~getChar(detagged))), true, true);
                            break;
                        }
                        case TAG_INT: {
                            setSlot(0, tagValue(&typeInt, newIntValue(~getInt(detagged))), true, true);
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
                    setSlot(0, newIntValue(-getInt(a)), false, false);
                    break;
                }
                case OP_NEGATE_FLOAT: {
                    Value a = stack[stackStartSize - 1];
                    setSlot(0, newFloatValue(-getFloat(a)), false, false);
                    break;
                }
                case OP_NEGATE_TAGGED: {
                    Value a = stack[stackStartSize - 1];

                    TaggedValue* taggedValueA = (TaggedValue*) a.object;

                    uint8_t typeTag = getTypeTag(taggedValueA->tagType);
                    Value detagged = detagValue(a);
                    switch(typeTag) {
                        case TAG_CHAR: {
                            setSlot(0, tagValue(&typeChar, newCharValue(-getChar(detagged))), true, true);
                            break;
                        }
                        case TAG_INT: {
                            setSlot(0, tagValue(&typeInt, newIntValue(-getInt(detagged))), true, true);
                            break;
                        }
                        case TAG_FLOAT: {
                            setSlot(0, tagValue(&typeFloat, newFloatValue(-getFloat(detagged))), true, true);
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
                    popSlot(false);
                    Value a = stack[stackStartSize - 2];
                    setSlot(0, newIntValue(getInt(a) + getInt(b)), false, false);
                    break;
                }
                case OP_ADD_FLOAT: {
                    Value b = stack[stackStartSize - 1];
                    popSlot(false);
                    Value a = stack[stackStartSize - 2];
                    setSlot(0, newFloatValue(getFloat(a) + getFloat(b)), false, false);
                    break;
                }
                case OP_CONCATENATE: {
                    Value b = stack[stackStartSize - 1];
                    popSlot(true);
                    Value a = stack[stackStartSize - 2];

                    char* resultString = getString(a);
                    char* bString = getString(b);
                    strcat(resultString, bString);
                    delete[] bString;
                    
                    setSlot(0, newStringValue(resultString), true, true);
                    setSlot(0, stringDeduplicator.addReference(stack[stackStartSize - 2]), true, true);
                    break;
                }
                case OP_ADD_TAGGED: {
                    Value b = stack[stackStartSize - 1];
                    TaggedValue* taggedValueB = (TaggedValue*) b.object;
                    uint8_t bTypeTag = getTypeTag(taggedValueB->tagType);
                    Value bDetagged = detagValue(b);
                    popSlot(true);

                    Value a = stack[stackStartSize - 2];
                    TaggedValue* taggedValueA = (TaggedValue*) a.object;
                    uint8_t aTypeTag = getTypeTag(taggedValueA->tagType);
                    Value aDetagged = detagValue(a);

                    Value result;

                    switch(aTypeTag) {
                        case TAG_STRING: {
                            char* aValue = getString(aDetagged);

                            switch(bTypeTag) {
                                case TAG_STRING: {
                                    char* bValue = getString(bDetagged);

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

                    setSlot(0, result, true, true);
                    break;
                }
                case OP_SUBTRACT_TAGGED: {
                    Value b = stack[stackStartSize - 1];
                    TaggedValue* taggedValueB = (TaggedValue*) b.object;
                    uint8_t bTypeTag = getTypeTag(taggedValueB->tagType);
                    Value bDetagged = detagValue(b);
                    popSlot(true);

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

                    setSlot(0, result, true, true);
                    break;
                }
                case OP_MULTIPLY_INT: {
                    Value b = stack[stackStartSize - 1];
                    popSlot(false);
                    Value a = stack[stackStartSize - 2];
                    setSlot(0, newIntValue(getInt(a) * getInt(b)), false, false);
                    break;
                }
                case OP_MULTIPLY_FLOAT: {
                    Value b = stack[stackStartSize - 1];
                    popSlot(false);
                    Value a = stack[stackStartSize - 2];
                    setSlot(0, newFloatValue(getFloat(a) * getFloat(b)), false, false);
                    break;
                }
                case OP_MULTIPLY_TAGGED: {
                    Value b = stack[stackStartSize - 1];
                    TaggedValue* taggedValueB = (TaggedValue*) b.object;
                    uint8_t bTypeTag = getTypeTag(taggedValueB->tagType);
                    Value bDetagged = detagValue(b);
                    popSlot(true);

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

                    setSlot(0, result, true, true);
                    break;
                }
                case OP_DIVIDE_INT: {
                    Value b = stack[stackStartSize - 1];
                    popSlot(false);
                    Value a = stack[stackStartSize - 2];
                    setSlot(0, newIntValue(getInt(a) / getInt(b)), false, false);
                    break;
                }
                case OP_DIVIDE_FLOAT: {
                    Value b = stack[stackStartSize - 1];
                    popSlot(false);
                    Value a = stack[stackStartSize - 2];
                    setSlot(0, newFloatValue(getFloat(a) / getFloat(b)), false, false);
                    break;
                }
                case OP_DIVIDE_TAGGED: {
                    Value b = stack[stackStartSize - 1];
                    TaggedValue* taggedValueB = (TaggedValue*) b.object;
                    uint8_t bTypeTag = getTypeTag(taggedValueB->tagType);
                    Value bDetagged = detagValue(b);
                    popSlot(true);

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

                    setSlot(0, result, true, true);
                    break;
                }
                case OP_EXPONENTIATE_INT: {
                    Value b = stack[stackStartSize - 1];
                    popSlot(false);
                    Value a = stack[stackStartSize - 2];
                    setSlot(0, newIntValue(pow(getInt(a), getInt(b))), false, false);
                    break;
                }
                case OP_EXPONENTIATE_FLOAT: {
                    Value b = stack[stackStartSize - 1];
                    popSlot(false);
                    Value a = stack[stackStartSize - 2];
                    setSlot(0, newFloatValue(pow(getFloat(a), getFloat(b))), false, false);
                    break;
                }
                case OP_EXPONENTIATE_TAGGED: {
                    Value b = stack[stackStartSize - 1];
                    TaggedValue* taggedValueB = (TaggedValue*) b.object;
                    uint8_t bTypeTag = getTypeTag(taggedValueB->tagType);
                    Value bDetagged = detagValue(b);
                    popSlot(true);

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

                    setSlot(0, result, true, true);
                    break;
                }
                case OP_EQUAL_INT: {
                    Value b = stack[stackStartSize - 1];
                    popSlot(false);
                    Value a = stack[stackStartSize - 2];
                    setSlot(0, newBoolValue(getInt(a) == getInt(b)), false, false);
                    break;
                }
                case OP_EQUAL_FLOAT: {
                    Value b = stack[stackStartSize - 1];
                    popSlot(false);
                    Value a = stack[stackStartSize - 2];
                    setSlot(0, newBoolValue(getFloat(a) == getFloat(b)), false, false);
                    break;
                }
                case OP_EQUAL_STRING: {
                    Value b = stack[stackStartSize - 1];
                    popSlot(true);
                    Value a = stack[stackStartSize - 2];

                    setSlot(0, newBoolValue(a.object == b.object), true, false);

                    break;
                }
                case OP_EQUAL_TAGGED: {
                    Value b = stack[stackStartSize - 1];
                    TaggedValue* taggedValueB = (TaggedValue*) b.object;
                    uint8_t bTypeTag = getTypeTag(taggedValueB->tagType);
                    Value bDetagged = detagValue(b);
                    popSlot(true);

                    Value a = stack[stackStartSize - 2];
                    TaggedValue* taggedValueA = (TaggedValue*) a.object;
                    uint8_t aTypeTag = getTypeTag(taggedValueA->tagType);
                    Value aDetagged = detagValue(a);

                    bool result;

                    switch(aTypeTag) {
                        TAG_STRING: {
                            if(bTypeTag == TAG_STRING) {
                                result = a.object == b.object;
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

                    setSlot(0, newBoolValue(result), true, false);
                    break;
                }
                case OP_LESS_INT: {
                    Value b = stack[stackStartSize - 1];
                    popSlot(false);
                    Value a = stack[stackStartSize - 2];
                    setSlot(0, newBoolValue(getInt(a) < getInt(b)), false, false);
                    break;
                }
                case OP_LESS_FLOAT: {
                    Value b = stack[stackStartSize - 1];
                    popSlot(false);
                    Value a = stack[stackStartSize - 2];
                    setSlot(0, newBoolValue(getFloat(a) < getFloat(b)), false, false);
                    break;
                }
                case OP_LESS_TAGGED: {
                    Value b = stack[stackStartSize - 1];
                    TaggedValue* taggedValueB = (TaggedValue*) b.object;
                    uint8_t bTypeTag = getTypeTag(taggedValueB->tagType);
                    Value bDetagged = detagValue(b);
                    popSlot(true);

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

                    setSlot(0, newBoolValue(result), true, false);
                    break;
                }
                case OP_GREATER_INT: {
                    Value b = stack[stackStartSize - 1];
                    popSlot(false);
                    Value a = stack[stackStartSize - 2];
                    setSlot(0, newBoolValue(getInt(a) > getInt(b)), false, false);
                    break;
                }
                case OP_GREATER_FLOAT: {
                    Value b = stack[stackStartSize - 1];
                    popSlot(false);
                    Value a = stack[stackStartSize - 2];
                    setSlot(0, newBoolValue(getFloat(a) > getFloat(b)), false, false);
                    break;
                }
                case OP_GREATER_TAGGED: {
                    Value b = stack[stackStartSize - 1];
                    TaggedValue* taggedValueB = (TaggedValue*) b.object;
                    uint8_t bTypeTag = getTypeTag(taggedValueB->tagType);
                    Value bDetagged = detagValue(b);
                    popSlot(true);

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

                    setSlot(0, newBoolValue(result), true, false);
                    break;
                }
                case OP_AND_INT: {
                    Value b = stack[stackStartSize - 1];
                    popSlot(false);
                    Value a = stack[stackStartSize - 2];
                    setSlot(0, newIntValue(getInt(a) & getInt(b)), false, false);
                    break;
                }
                case OP_AND_TAGGED: {
                    Value b = stack[stackStartSize - 1];
                    TaggedValue* taggedValueB = (TaggedValue*) b.object;
                    uint8_t bTypeTag = getTypeTag(taggedValueB->tagType);
                    Value bDetagged = detagValue(b);
                    popSlot(true);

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

                    setSlot(0, result, true, true);
                    break;
                }
                case OP_OR_INT: {
                    Value b = stack[stackStartSize - 1];
                    popSlot(false);
                    Value a = stack[stackStartSize - 2];
                    setSlot(0, newIntValue(getInt(a) | getInt(b)), false, false);
                    break;
                }
                case OP_OR_TAGGED: {
                    Value b = stack[stackStartSize - 1];
                    TaggedValue* taggedValueB = (TaggedValue*) b.object;
                    uint8_t bTypeTag = getTypeTag(taggedValueB->tagType);
                    Value bDetagged = detagValue(b);
                    popSlot(true);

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

                    setSlot(0, result, true, true);
                    break;
                }
                case OP_XOR_INT: {
                    Value b = stack[stackStartSize - 1];
                    popSlot(false);
                    Value a = stack[stackStartSize - 2];
                    setSlot(0, newIntValue(getInt(a) ^ getInt(b)), false, false);
                    break;
                }
                case OP_XOR_TAGGED: {
                    Value b = stack[stackStartSize - 1];
                    TaggedValue* taggedValueB = (TaggedValue*) b.object;
                    uint8_t bTypeTag = getTypeTag(taggedValueB->tagType);
                    Value bDetagged = detagValue(b);
                    popSlot(true);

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

                    setSlot(0, result, true, true);
                    break;
                }
                case OP_LEFT_SHIFT_INT: {
                    Value b = stack[stackStartSize - 1];
                    popSlot(false);
                    Value a = stack[stackStartSize - 2];
                    setSlot(0, newIntValue(getInt(a) << getInt(b)), false, false);
                    break;
                }
                case OP_LEFT_SHIFT_TAGGED: {
                    Value b = stack[stackStartSize - 1];
                    TaggedValue* taggedValueB = (TaggedValue*) b.object;
                    uint8_t bTypeTag = getTypeTag(taggedValueB->tagType);
                    Value bDetagged = detagValue(b);
                    popSlot(true);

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

                    setSlot(0, result, true, true);
                    break;
                }
                case OP_RIGHT_SHIFT_INT: {
                    Value b = stack[stackStartSize - 1];
                    popSlot(false);
                    Value a = stack[stackStartSize - 2];
                    setSlot(0, newIntValue(getInt(a) >> getInt(b)), false, false);
                    break;
                }
                case OP_RIGHT_SHIFT_TAGGED: {
                    Value b = stack[stackStartSize - 1];
                    TaggedValue* taggedValueB = (TaggedValue*) b.object;
                    uint8_t bTypeTag = getTypeTag(taggedValueB->tagType);
                    Value bDetagged = detagValue(b);
                    popSlot(true);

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

                    setSlot(0, result, true, true);
                    break;
                }
                case OP_MARK_OBJECT_STACK_SLOT: {
                    addObjectStackAddress(stack.size() - 1);
                    break;
                }
                case OP_PRINT: {
                    char* string = getString(stack[stackStartSize - 1]);
                    popSlot(true);
                    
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
                    popSlot(true);
                    if(stack.size() == getObjectStackAddress()) {
                        popObjectStackAddress();
                    }
                    break;
                }
                case OP_SET: {
                    Value value = stack[stack.size() - 1];
                    Value varPos = stack[stack.size() - 2];

                    bool isObject = !getTagType(getInt(stack[getInt(varPos) - 2]) & 255)->inPlace;

                    setSlot(1, value, false, isObject);
                    popSlot(isObject);

                    setSlot(stack.size() - 1 - getInt(varPos), value, isObject, isObject);

                    break;
                }
                case OP_SET_MEMBER: {
                    Value value = stack[stack.size() - 1];
                    Value varPos = stack[stack.size() - 2];
                    ClassInstance* instance = (ClassInstance*) stack[stack.size() - 3].object;

                    bool isObject = !instance->classDef->varTypes[getInt(varPos)]->inPlace;

                    instance->varValues[getInt(varPos)] = value;
                    setSlot(2, value, true, isObject);
                    popSlot(isObject);
                    popSlot(false);

                    break;
                }
                case OP_ADD_FUNC_STACK_OFFSET: {
                    Value newValue = newIntValue(getInt(stack[stackStartSize - 1]) + funcStackOffset);
                    setSlot(0, newValue, false, false);
                    break;
                }
                case OP_GET_IN_PLACE: {
                    int stackStartSize = stack.size();

                    Value varPos = stack[stackStartSize - 1];

                    setSlot(0, stack[getInt(varPos)], false, false);

                    break;
                }
                case OP_GET_OBJECT: {
                    Value varPos = stack[stackStartSize - 1];

                    setSlot(0, stack[getInt(varPos)], false, true);

                    break;
                }
                case OP_GET_MEMBER: {
                    Value varPos = stack.back();
                    popSlot(false);
                    ClassInstance* instance = (ClassInstance*) stack.back().object;

                    Value newValue = instance->varValues[varPos.i];
                    bool isObject = !instance->classDef->varTypes[varPos.i]->inPlace;

                    setSlot(0, newValue, false, true);

                    break;
                }
                case OP_CALL: {
                    Callable* callable = (Callable*) stack[stackStartSize - 1].object;
                    // if(callable->name != nullptr) {
                    //     printf("Running callable %s\n", getString(Value(callable->name)));
                    // }
                    // else {
                    //     printf("Running lambda\n");
                    // }
                    callStack.push_back(callable);
                    popSlot(true);

                    if(callable->callableType == WOLF_CALLABLE) {
                        WolfCallable* wolfCallable = (WolfCallable*) callable;

                        size_t oldIndex = index;
                        Chunk* oldChunk = chunk;
                        uint32_t oldFuncStackOffset = funcStackOffset;

                        int64_t paramSlotCount = getInt(stack.back());
                        popSlot(false);

                        chunk = wolfCallable->chunk;
                        index = 0;
                        funcStackOffset = stack.size() - paramSlotCount;

                        if(wolfCallable->frozenClassInstance != nullptr) {
                            stack.push_back(Value(wolfCallable->frozenClassInstance));
                        }

                        for(int i = 0; i < wolfCallable->frozenVars.size(); i++) {
                            stack.push_back(Value(wolfCallable->frozenVars[i]));
                        }

                        run();

                        chunk = oldChunk;
                        index = oldIndex;
                        funcStackOffset = oldFuncStackOffset;
                    }
                    else {
                        int64_t paramSlotCount = getInt(stack.back());
                        popSlot(false);
                        int64_t paramCount = paramSlotCount / 3;

                        pauseGC();

                        vector<Value> paramValues = {};
                        vector<bool> paramsAreObjects = {};

                        for(int64_t i = 0; i < paramCount; i++) {
                            paramValues.push_back(stack.back());
                            bool isObject = getObjectStackAddress() == stack.size() - 1;
                            paramsAreObjects.push_back(isObject);
                            popSlot(isObject);
                            popSlot(true);
                            popSlot(false);
                        }

                        while(!paramValues.empty()) {
                            stack.push_back(paramValues.back());
                            if(paramsAreObjects.back()) {
                                addObjectStackAddress(stack.size() - 1);
                            }
                            paramValues.pop_back();
                            paramsAreObjects.pop_back();
                        }

                        unpauseGC();

                        NativeCallable* nativeCallable = (NativeCallable*) callable;
                        nativeCallable->definition(this);
                    }

                    callStack.pop_back();

                    break;
                }
		        case OP_CREATE_CLASS_INSTANCE: {
                    Type* classType = (Type*) stack.back().i;

                    printf("Class type %s\n", classType->name);

                    ClassInstance* classInstance = new ClassInstance(classType, {});
                    printf("Created class instance\n");
                    setSlot(0, classInstance, false, true);
                    registerObject(classInstance);
                    printf("Registered class instance\n");

                    for(int i = 0; i < classType->classDef->varTypes.size(); i++) {
                        printf("Accessing var at %d\n", i);
                        Type* varType = classType->classDef->varTypes[i];
                        classInstance->varValues.push_back(stack[stack.size() - 2]);
                        setSlot(1, classInstance, !varType->inPlace, true);
                        popSlot(true);
                    }

                    printf("Got members\n");

                    break;
                }
                case OP_DUPLICATE_LAMBDA: {
                    Value lambda = stack.back();

                    WolfCallable* callable = (WolfCallable*) lambda.object;
                    WolfCallable* duplicateCallable = new WolfCallable(
                        callable->returnType,
                        callable->paramTypes,
                        callable->name,
                        callable->chunk,
                        callable->frozenVars,
                        callable->frozenObjectAddresses,
                        callable->frozenClassInstance
                    );

                    setSlot(0, duplicateCallable, true, true);

                    registerObject(duplicateCallable);

                    break;
                }
                case OP_FREEZE_TO_LAMBDA: {
                    Value varValue = stack[stackStartSize - 1];
                    Value varName = stack[stackStartSize - 2];
                    Value varTypeAndDepth = stack[stackStartSize - 3];
                    Value lambda = stack[stackStartSize - 4];

                    Type* varType = getTagType(varTypeAndDepth.i & 255);

                    varTypeAndDepth.i = (varTypeAndDepth.i & 255) | (1 << 8);

                    WolfCallable* callable = (WolfCallable*) lambda.object;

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

                    popSlot(true);
                    popSlot(true);
                    popSlot(false);

                    setSlot(0, lambda, true, true);

                    break;
                }
                case OP_FREEZE_CLASS_INSTANCE_TO_LAMBDA: {
                    int64_t classStackSlot = getInt(stack.back());
                    popSlot(false);
                    Value lambda = stack.back();

                    WolfCallable* callable = (WolfCallable*) lambda.object;

                    callable->frozenClassInstance = (ClassInstance*) stack[classStackSlot].object;

                    break;
                }
                case OP_END_BLOCK: {
                    uint8_t depth = readByte();

                    endBlock(depth);

                    break;
                }
                case OP_GOTO_COND: {
                    Value cond = stack[stackStartSize - 1];
                    popSlot(false);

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
                    
                    setSlot(0, convertType(oldTag, newTag, stack[stackStartSize - 1], stringDeduplicator),
                            true, !getTagType(newTag)->inPlace);
                    break;
                }
                case OP_DETAG_AS: {
                    uint8_t newTag = readByte();

                    uint8_t oldTag = getTypeTag(((TaggedValue*) stack[stackStartSize - 1].object)->tagType);
                    Value detagged = detagValue(stack[stackStartSize - 1]);

                    setSlot(0, convertType(oldTag, newTag, detagged, stringDeduplicator), true,
                            !getTagType(newTag)->inPlace);
                    break;
                }
                case OP_TAG: {
                    uint8_t tag = readByte();

                    setSlot(0, tagValue(getTagType(tag), stack[stackStartSize - 1]), true, true);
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
            popSlot(true);
        }
        while(!userDefinedClassTypes.empty()) {
            delete userDefinedClassTypes.back();
            userDefinedClassTypes.pop_back();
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