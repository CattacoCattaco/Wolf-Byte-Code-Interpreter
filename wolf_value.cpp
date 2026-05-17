#include <cstring>
#include <stdio.h>
#include <stdlib.h>

#include "wolf_value.h"
#include "wolf_memory_manager.h"

uint8_t emptyByte = 0;
uint8_t trueByte = 0;

uint8_t defaultInt[8] = {0, 0, 0, 0, 0, 0, 0, 0};
uint8_t defaultFloat[4] = {0, 0, 0, 0};

Type typeAny = {
    .name = "any",
    .inherits = NULL,
    .defaultValue = &emptyByte,
};

Type typeError = {
    .name = "error",
    .inherits = &typeAny,
    .defaultValue = &emptyByte,
};

Type typeNullable = {
    .name = "nullable",
    .inherits = &typeAny,
    .defaultValue = &emptyByte,
};

Type typeBool = {
    .name = "bool",
    .inherits = &typeAny,
    .defaultValue = &emptyByte,
};

Type typeNumber = {
    .name = "num",
    .inherits = &typeAny,
    .defaultValue = &emptyByte,
};

Type typeChar = {
    .name = "char",
    .inherits = &typeNumber,
    .defaultValue = &emptyByte,
};

Type typeInt = {
    .name = "int",
    .inherits = &typeNumber,
    .defaultValue = defaultInt,
};

Type typeFloat = {
    .name = "float",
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

Value newNumberValue(const char* source) {
    if(strstr(source, ".") == NULL) {
        return newIntValue(_strtoi64(source, NULL, 10));
    }
    else {
        return newFloatValue(strtof(source, NULL));
    }
}

Value newNumberValueAsNum(const char* source) {
    if(strstr(source, ".") == NULL) {
        Value intValue = newIntValue(_strtoi64(source, NULL, 10));
        return newNumberValueFromInt(intValue);
    }
    else {
        Value floatValue = newFloatValue(strtof(source, NULL));
        return newNumberValueFromFloat(floatValue);
    }
}

Value newNumberValueFromChar(Value charValue) {
    Value numberValue;
    numberValue = (Value)malloc(2);
    numberValue[0] = NUMBER_CHAR;
    numberValue[1] = charValue[0];
    return numberValue;
}

Value newNumberValueFromInt(Value intValue) {
    Value numberValue;
    numberValue = (Value)malloc(9);
    numberValue[0] = NUMBER_INT;
    for(int i = 0; i < 8; i++) {
        numberValue[i + 1] = intValue[i];
    }
    return numberValue;
}

Value newNumberValueFromFloat(Value floatValue) {
    Value numberValue;
    numberValue = (Value)malloc(5);
    numberValue[0] = NUMBER_FLOAT;
    for(int i = 0; i < 4; i++) {
        numberValue[i + 1] = floatValue[i];
    }
    return numberValue;
}

Value newCharValue(char amount) {
    Value value;
    value = (Value)malloc(1);
    memcpy(value, &amount, sizeof(amount));
    return value;
}

Value newIntValue(int64_t amount) {
    Value value;
    value = (Value)malloc(8);
    memcpy(value, &amount, sizeof(amount));
    return value;
}

Value newFloatValue(float amount) {
    Value value;
    value = (Value)malloc(4);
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

void printChar(Value value) {
    printf("%d", getChar(value));
}

void printInt(Value value) {
    printf("%d", getInt(value));
}

void printFloat(Value value) {
    printf("%f", getFloat(value));
}

Type getSurperiorNumberType(Type a, Type b) {
    if(a == typeFloat or b == typeFloat) return typeFloat;
    if(a == typeInt or b == typeInt) return typeInt;
    return typeChar;
}