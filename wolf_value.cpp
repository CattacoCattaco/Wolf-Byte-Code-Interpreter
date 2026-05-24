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
    .getSizeFn = getTaggedValueSize,
};

Type typeError = {
    .name = "error",
    .inherits = &typeAny,
    .defaultValue = &emptyByte,
    .getSizeFn = getErrorSize,
};

Type typeNullable = {
    .name = "nullable",
    .inherits = &typeAny,
    .defaultValue = &emptyByte,
    .getSizeFn = getNullableSize,
};

Type typeBool = {
    .name = "bool",
    .inherits = &typeAny,
    .defaultValue = &emptyByte,
    .getSizeFn = getBoolSize,
};

Type typeNumber = {
    .name = "num",
    .inherits = &typeAny,
    .defaultValue = &emptyByte,
    .getSizeFn = getTaggedValueSize,
};

Type typeChar = {
    .name = "char",
    .inherits = &typeNumber,
    .defaultValue = &emptyByte,
    .getSizeFn = getCharSize,
};

Type typeInt = {
    .name = "int",
    .inherits = &typeNumber,
    .defaultValue = defaultInt,
    .getSizeFn = getIntSize,
};

Type typeFloat = {
    .name = "float",
    .inherits = &typeNumber,
    .defaultValue = defaultFloat,
    .getSizeFn = getFloatSize,
};

Type typeBool64 = {
    .name = "bool64 (internal)",
    .inherits = &typeNumber,
    .defaultValue = defaultInt,
    .getSizeFn = getIntSize,
};

uint32_t getTaggedValueSize(Value value) {
    return getTagType(value[0]).getSizeFn(detagValue(value));
}

uint32_t getErrorSize(Value value) {
    return 0;
}

uint32_t getNullableSize(Value value) {
    return 0;
}

uint32_t getBoolSize(Value value) {
    return 1;
}

uint32_t getCharSize(Value value) {
    return 1;
}

uint32_t getIntSize(Value value) {
    return 8;
}

uint32_t getFloatSize(Value value) {
    return 4;
}

Value tagValue(Type originalType, Value untagged) {
    uint32_t untaggedSize = originalType.getSizeFn(untagged);
    Value tagged = new uint8_t[untaggedSize + 1];
    uint8_t tag;
    if(originalType == typeNullable) tag = TAG_NULLABLE;
    else if(originalType == typeBool) tag = TAG_BOOL;
    else if(originalType == typeChar) tag = TAG_CHAR;
    else if(originalType == typeInt) tag = TAG_INT;
    else if(originalType == typeFloat) tag = TAG_FLOAT;
    // Other types should already be tagged.
    else return untagged;

    tagged[0] = tag;
    for(int i = 0; i < untaggedSize; i++) {
        tagged[i + 1] = untagged[i];
    }
    return tagged;
}

Type getTagType(uint8_t tag) {
    switch(tag) {
        case TAG_NULLABLE: return typeNullable;
        case TAG_BOOL: return typeBool;
        case TAG_CHAR: return typeChar;
        case TAG_INT: return typeInt;
        case TAG_FLOAT: return typeFloat;
    }

    return typeAny;
}

Value detagValue(Value tagged) {
    Type type = getTagType(tagged[0]);
    uint32_t taggedSize = type.getSizeFn(&tagged[1]);
    Value untagged = new uint8_t[taggedSize - 1];

    for(int i = 0; i < taggedSize - 1; i++) {
        untagged[i] = tagged[i + 1];
    }

    return tagged;
}

Value newNullValue() {
    return &emptyByte;
}

Value newBoolValue(bool isTrue) {
    Value value;
    value = isTrue ? new uint8_t[1]{255} : new uint8_t[1]{0};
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
        return tagValue(typeInt, intValue);
    }
    else {
        Value floatValue = newFloatValue(strtof(source, NULL));
        return tagValue(typeFloat, floatValue);
    }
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

bool getBool(Value value) {
    return value[0] == 0 ? false : true;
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

void printBool(Value value) {
    printf(value[0] == 0 ? "false" : "true");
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