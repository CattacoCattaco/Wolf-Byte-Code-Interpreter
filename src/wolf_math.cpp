#include <stdio.h>

#include "wolf_math.h"

vector<uint8_t> getIntBytes(uint64_t intValue, uint8_t byteCount) {
    vector<uint8_t> bytes = {};

    if(byteCount > 8) {
        byteCount = 8;
    }

    for(uint8_t i = byteCount - 1; i < 8; i--) {
        uint8_t shift = i * 8;
        uint8_t byte = intValue >> shift;
        bytes.push_back(byte);
        intValue ^= static_cast<uint64_t>(byte) << shift;
    }

    return bytes;
}

uint64_t getBytesAsInt(vector<uint8_t> bytes) {
    uint8_t byteCount = bytes.size();

    if(byteCount > 8) {
        byteCount = 8;
    }

    uint64_t result = 0;

    for(uint8_t i = byteCount - 1; i < 8; i--) {
        uint8_t shift = i * 8;
        uint8_t byte = bytes[byteCount - 1 - i];
        result |= static_cast<uint64_t>(byte) << shift;
    }

    return result;
}