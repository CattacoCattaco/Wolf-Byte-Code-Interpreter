#ifndef wolf_chunk_h
#define wolf_chunk_h

#include "wolf_common.h"
#include "wolf_resizable_array.h"
#include "wolf_value.h"

typedef enum {
    OP_CONSTANT,
    OP_CONSTANT_LONG,
    OP_TERNARY,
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
    OP_EQUAL_FLOAT,
    OP_EQUAL_INT,
    OP_EQUAL_STRING,
    OP_EQUAL_TAGGED,
    OP_LESS_INT,
    OP_LESS_FLOAT,
    OP_LESS_TAGGED,
    OP_GREATER_INT,
    OP_GREATER_FLOAT,
    OP_GREATER_TAGGED,
    OP_PRINT_BOOL,
    OP_PRINT_CHAR,
    OP_PRINT_INT,
    OP_PRINT_FLOAT,
    OP_PRINT_STRING,
    OP_PRINT_TAGGED,
    OP_CONVERT_STATIC,
    OP_DETAG_AS,
    OP_TAG,
    OP_RETURN,
} OpCode;

struct LineNumber {
    uint8_t byteLength;
    unsigned int lineNum;
};

struct Chunk {
    ResizableArray<uint8_t> code;
    ResizableArray<Value> constants;
    ResizableArray<LineNumber> lineNumbers;

    Chunk() {
        code = ResizableArray<uint8_t>(32);
        constants = ResizableArray<Value>(16);
        lineNumbers = ResizableArray<LineNumber>(8);
    }

    void writeConstant(Value value, unsigned int lineNum) {
        unsigned int address = appendConstant(value);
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
    }

    void writeByte(uint8_t byte, unsigned int lineNum) {
        code.append(byte);
        addByteToLine(lineNum);
    }

    void addByteToLine(unsigned int lineNum) {
        int length = lineNumbers.count;
        if(lineNumbers.count == 0 || lineNumbers[-1].lineNum != lineNum
                || lineNumbers[-1].byteLength == 255) {
            lineNumbers.append(LineNumber{1, lineNum});
        }
        else {
            lineNumbers[-1].byteLength += 1;
        }
    }

    unsigned int getLine(unsigned int byteNum) {
        unsigned int lineNumsIndex = 0;
        for(unsigned int currentByte = 0; currentByte < byteNum;) {
            currentByte += lineNumbers[(int) lineNumsIndex].byteLength;
            if(currentByte <= byteNum) {
                lineNumsIndex++;
            }
        }

        return lineNumbers[lineNumsIndex].lineNum;
    }

    unsigned int appendConstant(Value value) {
        constants.append(value);
        return constants.count - 1;
    }

    void free() {
        code = code.free();
        constants = constants.free();
    }
};

#endif