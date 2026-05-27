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

Type typeString = {
    .name = "string",
    .inherits = &typeAny,
    .defaultValue = &emptyByte,
    .getSizeFn = getStringSize,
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

uint32_t getStringSize(Value value) {
    uint32_t length;

    memcpy(&length, value, 4);

    return length + 4;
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

uint8_t getTypeTag(Type type) {
    if(type == typeNullable) return TAG_NULLABLE;
    if(type == typeBool) return TAG_BOOL;
    if(type == typeString) return TAG_STRING;
    if(type == typeNumber) return TAG_NUMBER;
    if(type == typeChar) return TAG_CHAR;
    if(type == typeInt) return TAG_INT;
    if(type == typeFloat) return TAG_FLOAT;
    if(type == typeBool64) return TAG_BOOL64;

    return TAG_NONE;
}

Value tagValue(Type originalType, Value untagged) {
    uint32_t untaggedSize = originalType.getSizeFn(untagged);
    Value tagged = new uint8_t[untaggedSize + 1];
    uint8_t tag = getTypeTag(originalType);
    
    if(originalType == typeAny || originalType == typeNumber) return untagged;

    tagged[0] = tag;
    memcpy(&tagged[1], untagged, untaggedSize + 1);
    return tagged;
}

Type getTagType(uint8_t tag) {
    switch(tag) {
        case TAG_NULLABLE: return typeNullable;
        case TAG_BOOL: return typeBool;
        case TAG_STRING: return typeString;
        case TAG_CHAR: return typeChar;
        case TAG_NUMBER: return typeNumber;
        case TAG_INT: return typeInt;
        case TAG_FLOAT: return typeFloat;
        case TAG_BOOL64: return typeBool64;
    }

    return typeAny;
}

Value detagValue(Value tagged) {
    Type type = getTagType(tagged[0]);
    uint32_t untaggedSize = type.getSizeFn(&tagged[1]);
    Value untagged = new uint8_t[untaggedSize];

    memcpy(untagged, &tagged[1], untaggedSize);

    return untagged;
}

Value newNullValue() {
    return &emptyByte;
}

Value newBoolValue(bool isTrue) {
    Value value;
    value = isTrue ? new uint8_t[1]{255} : new uint8_t[1]{0};
    return value;
}

Value newStringValue(const char* characters) {
    uint32_t length = strlen(characters);

    Value value = new uint8_t[4 + length];

    memcpy(value, &length, 4);
    memcpy(&value[4], characters, length);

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

char* getString(Value value) {
    uint32_t length;
    memcpy(&length, value, 4);

    char* result = new char[length + 1];
    memcpy(result, &value[4], length);
    result[length] = '\0';

    return result;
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

Value convertType(uint8_t oldTypeTag, uint8_t newTypeTag, Value oldValue) {
    if(oldTypeTag == newTypeTag) {
        return oldValue;
    }

    switch(oldTypeTag) {
        case TAG_BOOL: {
            bool value = getBool(oldValue);

            switch(newTypeTag) {
                case TAG_NULLABLE: {
                    return newNullValue();
                }
                case TAG_CHAR: {
                    return newCharValue(value ? 1 : 0);
                }
                case TAG_INT: {
                    return newIntValue(value ? 1 : 0);
                }
                case TAG_FLOAT: {
                    return newFloatValue(value ? 1.0f : 0.0f);
                }
                case TAG_BOOL64: {
                    return newIntValue(value ? -1 : 0);
                }
            }
        }
        case TAG_CHAR: {
            char value = getChar(oldValue);

            switch(newTypeTag) {
                case TAG_NULLABLE: {
                    return newNullValue();
                }
                case TAG_BOOL: {
                    return newBoolValue(value != 0);
                }
                case TAG_INT: {
                    return newIntValue(static_cast<int64_t>(value));
                }
                case TAG_FLOAT: {
                    return newFloatValue(static_cast<float>(value));
                }
            }
        }
        case TAG_INT: {
            int64_t value = getInt(oldValue);

            switch(newTypeTag) {
                case TAG_NULLABLE: {
                    return newNullValue();
                }
                case TAG_BOOL: {
                    return newBoolValue(value != 0);
                }
                case TAG_CHAR: {
                    return newCharValue(static_cast<char>(value));
                }
                case TAG_FLOAT: {
                    return newFloatValue(static_cast<float>(value));
                }
            }
        }
        case TAG_FLOAT: {
            float value = getFloat(oldValue);

            switch(newTypeTag) {
                case TAG_NULLABLE: {
                    return newNullValue();
                }
                case TAG_BOOL: {
                    return newBoolValue(value != 0.0f);
                }
                case TAG_CHAR: {
                    return newCharValue(static_cast<char>(value));
                }
                case TAG_INT: {
                    return newFloatValue(static_cast<int64_t>(value));
                }
            }
        }
    }

    return newNullValue();
}

Type getSurperiorNumberType(Type a, Type b) {
    if(a == typeAny || b == typeAny) return typeAny;
    if(a == typeNumber || b == typeNumber) return typeNumber;
    if(a == typeFloat || b == typeFloat) return typeFloat;
    if(a == typeInt || b == typeInt) return typeInt;
    return typeChar;
}