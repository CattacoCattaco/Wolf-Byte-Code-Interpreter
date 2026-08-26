#ifndef wolf_chunk_h
#define wolf_chunk_h

#include <vector>

#include "wolf_common.h"
#include "wolf_value.h"

using std::vector;

typedef enum {
    OP_CONSTANT,
    OP_CONSTANT_LONG,
    OP_NOT_INT,
    OP_BIT_NOT_TAGGED,
    OP_NEGATE_INT,
    OP_NEGATE_FLOAT,
    OP_NEGATE_TAGGED,
    OP_ADD_INT,
    OP_ADD_FLOAT,
    OP_CONCATENATE,
    OP_ADD_TAGGED,
    OP_SUBTRACT_TAGGED,
    OP_MULTIPLY_INT,
    OP_MULTIPLY_FLOAT,
    OP_MULTIPLY_TAGGED,
    OP_DIVIDE_INT,
    OP_DIVIDE_FLOAT,
    OP_DIVIDE_TAGGED,
    OP_EXPONENTIATE_INT,
    OP_EXPONENTIATE_FLOAT,
    OP_EXPONENTIATE_TAGGED,
    OP_AND_INT,
    OP_AND_TAGGED,
    OP_OR_INT,
    OP_OR_TAGGED,
    OP_XOR_INT,
    OP_XOR_TAGGED,
    OP_LEFT_SHIFT_INT,
    OP_LEFT_SHIFT_TAGGED,
    OP_RIGHT_SHIFT_INT,
    OP_RIGHT_SHIFT_TAGGED,
    OP_EQUAL_INT,
    OP_EQUAL_FLOAT,
    OP_EQUAL_STRING,
    OP_EQUAL_TAGGED,
    OP_LESS_INT,
    OP_LESS_FLOAT,
    OP_LESS_TAGGED,
    OP_GREATER_INT,
    OP_GREATER_FLOAT,
    OP_GREATER_TAGGED,
    OP_MARK_OBJECT_STACK_SLOT,
    OP_PRINT,
    OP_DUPLICATE,
    OP_POP,
    OP_DUPLICATE_LAMBDA,
    OP_FREEZE_TO_LAMBDA,
    OP_FREEZE_CLASS_INSTANCE_TO_LAMBDA,
    OP_SET,
    OP_SET_MEMBER,
    OP_ADD_FUNC_STACK_OFFSET,
    OP_GET_IN_PLACE,
    OP_GET_OBJECT,
    OP_GET_MEMBER,
    OP_CALL,
    OP_CREATE_CLASS_INSTANCE,
    OP_END_BLOCK,
    OP_GOTO_COND,
    OP_GOTO_NO_COND,
    OP_CONVERT_STATIC,
    OP_DETAG_AS,
    OP_TAG,
    OP_RETURN,
    OP_RETURN_VALUE,
} OpCode;

struct LineNumber {
    uint8_t byteLength;
    unsigned int lineNum;
};

struct Chunk {
    vector<uint8_t> code;
    vector<Value> constants;
    vector<LineNumber> lineNumbers;
    vector<uint64_t> objectConstantAddresses;

    Chunk() {
        code = {};
        constants = {};
        lineNumbers = {};
        objectConstantAddresses = {};
    }

    void writeConstant(Value value, unsigned int lineNum, bool isObject) {
        int64_t address = getConstantAddress(value);
        if(address == -1) {
            address = appendConstant(value);

            if(isObject) {
                objectConstantAddresses.push_back(address);
            }
        }
        else if(isObject) {
            bool hasAddress = false;

            for(int i = 0; i < objectConstantAddresses.size(); i++) {
                if(objectConstantAddresses[i] == address) {
                    hasAddress = true;
                }
            }

            if(!hasAddress) {
                objectConstantAddresses.push_back(address);
            }
        }

        if(address <= 255) {
            writeByte(OP_CONSTANT, lineNum);
            writeByte(address, lineNum);
        }
        else if (address < (1 << 24)) {
            writeByte(OP_CONSTANT_LONG, lineNum);
            uint8_t byte_0 = address >> 16;
            uint8_t byte_1 = (address ^ (byte_0 << 16)) >> 8;
            uint8_t byte_2 = address ^ ((byte_0 << 16) | (byte_1 << 8));
            writeByte(byte_0, lineNum);
            writeByte(byte_1, lineNum);
            writeByte(byte_2, lineNum);
        }
        
        if(isObject) {
            writeByte(OP_MARK_OBJECT_STACK_SLOT, lineNum);
        }
    }

    void writeByte(uint8_t byte, unsigned int lineNum) {
        code.push_back(byte);
        addByteToLine(lineNum);
    }

    void addByteToLine(unsigned int lineNum) {
        int length = lineNumbers.size();
        if(length == 0 || lineNumbers[length - 1].lineNum != lineNum
                || lineNumbers[length - 1].byteLength == 255) {
            lineNumbers.push_back(LineNumber{1, lineNum});
        }
        else {
            lineNumbers[length - 1].byteLength += 1;
        }
    }

    unsigned int getLine(unsigned int byteNum) {
        unsigned int lineNumsIndex = 0;
        for(unsigned int currentByte = 0; currentByte < byteNum;) {
            currentByte += lineNumbers.at(lineNumsIndex).byteLength;
            if(currentByte <= byteNum) {
                lineNumsIndex++;
            }
        }

        return lineNumbers.at(lineNumsIndex).lineNum;
    }

    int64_t getConstantAddress(Value value) {
        int64_t constantCount = constants.size();
        for(int i = 0; i < constantCount; i++) {
            if(constants[i].i == value.i) {
                return i;
            }
        }
        
        return -1;
    }

    unsigned int appendConstant(Value value) {
        constants.push_back(value);
        return constants.size() - 1;
    }

    void free() {
        while(!code.empty()) {
            code.pop_back();
        }
        while(!constants.empty()) {
            constants.pop_back();
        }
        while(!lineNumbers.empty()) {
            lineNumbers.pop_back();
        }
    }
};

#endif