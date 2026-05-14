#include <cstring>
#include <stdio.h>
#include <stdlib.h>

#include "wolf_value.h"
#include "wolf_memory_manager.h"

typedef enum {
    NUMBER_CHAR,
    NUMBER_INT,
    NUMBER_FLOAT,
} NumberType;

uint8_t emptyByte = 0;
uint8_t trueByte = 0;

uint8_t defaultInt[8] = {0, 0, 0, 0, 0, 0, 0, 0};
uint8_t defaultFloat[4] = {0, 0, 0, 0};

Type typeAny = {
    .inherits = NULL,
    .defaultValue = &emptyByte,
};

Type typeNullable = {
    .inherits = &typeAny,
    .defaultValue = &emptyByte,
};

Type typeBool = {
    .inherits = &typeAny,
    .defaultValue = &emptyByte,
};

Type typeNumber = {
    .inherits = &typeAny,
    .defaultValue = &emptyByte,
};

Type typeChar = {
    .inherits = &typeNumber,
    .defaultValue = &emptyByte,
};

Type typeInt = {
    .inherits = &typeNumber,
    .defaultValue = defaultInt,
};

Type typeFloat = {
    .inherits = &typeNumber,
    .defaultValue = defaultFloat,
};

Value newNullValue() {
    return &emptyByte;
}

Value newBoolValue(bool isTrue) {
    Value value;
    value = isTrue ? &trueByte : &emptyByte;
    return value;
}

Value newNumberValue(const char* source, int length) {
    if(strstr(source, ".") == NULL) {
        return newIntValue(_strtoi64(source, NULL, 10));
    }
    else {
        return newFloatValue(strtof(source, NULL));
    }
}

Value newNumberValue(Value subtypeValue) {
    Value numberValue;
    switch(sizeof(subtypeValue)) {
        case 1: {
            numberValue = (Value)reallocate(numberValue, 1, size_t(2));
            numberValue[0] = NUMBER_CHAR;
            numberValue[1] = subtypeValue[0];
            return numberValue;
        }
        case 4: {
            numberValue = (Value)reallocate(numberValue, 4, size_t(5));
            numberValue[0] = NUMBER_FLOAT;
            for(int i = 0; i < 4; i++) {
                numberValue[i] = subtypeValue[i + 1];
            }
            return numberValue;
        }
        case 8: {
            numberValue = (Value)reallocate(numberValue, 8, size_t(9));
            numberValue[0] = NUMBER_INT;
            for(int i = 0; i < 8; i++) {
                numberValue[i] = subtypeValue[i + 1];
            }
            return numberValue;
        }
    }
}

Value newCharValue(char amount) {
    Value value;
    memcpy(value, &amount, sizeof(amount));
    return value;
}

Value newIntValue(int64_t amount) {
    Value bytes;
    bytes = (Value)malloc(8);
    memcpy(bytes, &amount, sizeof(amount));
    return bytes;
}

Value newFloatValue(float amount) {
    Value value;
    value = (Value)reallocate(value, sizeof(value), 4);
    memcpy(value, &amount, sizeof(amount));
    return value;
}

char getChar(Value value) {
    return (char) value[0];
}

int64_t getInt(Value value) {
    int64_t number;
    memcpy(&number, value, 8);
    return number;
}

float getFloat(Value value) {
    float number;
    memcpy(&number, value, 4);
    return number;
}

void printInt(Value value) {
    printf("%d", getInt(value));
}