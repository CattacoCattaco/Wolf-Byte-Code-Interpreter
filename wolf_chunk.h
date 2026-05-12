#ifndef wolf_chunk_h
#define wolf_chunk_h

#include "wolf_common.h"
#include "resizable_array.h"
#include "wolf_value.h"

typedef enum {
    OP_CONSTANT,
    OP_CONSTANT_LONG,
    OP_NEGATE,
    OP_BIT_NOT,
    OP_ADD,
    OP_MULTIPLY,
    OP_DIVIDE,
    OP_EXPONENTIATE,
    OP_BIT_AND,
    OP_BIT_OR,
    OP_BIT_XOR,
    OP_LEFT_SHIFT,
    OP_RIGHT_SHIFT,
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