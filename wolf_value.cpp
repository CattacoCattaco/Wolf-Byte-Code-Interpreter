#include <cstring>
#include <stdio.h>
#include <stdlib.h>

#include "wolf_value.h"
#include "wolf_memory_manager.h"

uint8_t emptyByte = 0;

Type typeVoid = {
    .name = "void",
    .inherits = NULL,
    .defaultValue = Value((uint64_t) 0),
    .getSizeFn = getTaggedValueSize,
};

Type typeAny = {
    .name = "any",
    .inherits = NULL,
    .defaultValue = Value((uint64_t) 0),
    .getSizeFn = getTaggedValueSize,
};

Type typeError = {
    .name = "error",
    .inherits = &typeAny,
    .defaultValue = Value((uint64_t) 0),
    .getSizeFn = getErrorSize,
};

Type typeNullable = {
    .name = "nullable",
    .inherits = &typeAny,
    .defaultValue = Value((uint64_t) 0),
    .getSizeFn = getNullableSize,
};

Type typeBool = {
    .name = "bool",
    .inherits = &typeAny,
    .defaultValue = Value((uint64_t) 0),
    .getSizeFn = getBoolSize,
    .inPlace = true,
};

Type typeString = {
    .name = "string",
    .inherits = &typeAny,
    .defaultValue = Value((uint64_t) 0),
    .getSizeFn = getStringSize,
};

Type typeNumber = {
    .name = "num",
    .inherits = &typeAny,
    .defaultValue = Value((uint64_t) 0),
    .getSizeFn = getTaggedValueSize,
};

Type typeChar = {
    .name = "char",
    .inherits = &typeNumber,
    .defaultValue = Value((char) 0),
    .getSizeFn = getCharSize,
    .inPlace = true,
};

Type typeInt = {
    .name = "int",
    .inherits = &typeNumber,
    .defaultValue = Value((uint64_t) 0),
    .getSizeFn = getIntSize,
    .inPlace = true,
};

Type typeFloat = {
    .name = "float",
    .inherits = &typeNumber,
    .defaultValue = Value(0.0f),
    .getSizeFn = getFloatSize,
    .inPlace = true,
};

uint32_t getTaggedValueSize(Value value) {
    uint8_t* bytes = getBytes(value);
    return getTagType(bytes[0]).getSizeFn(detagValue(value));
}

uint32_t getErrorSize(Value value) {
    return 0;
}

uint32_t getNullableSize(Value value) {
    return 0;
}

uint32_t getBoolSize(Value value) {
    return 8;
}

uint32_t getStringSize(Value value) {
    uint32_t length;

    memcpy(&length, value.bytes, 4);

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

    return TAG_NONE;
}

Value tagValue(Type originalType, Value untagged) {
    uint32_t untaggedSize = originalType.getSizeFn(untagged);
    Value tagged;
    uint8_t tag = getTypeTag(originalType);
    
    if(originalType == typeAny || originalType == typeNumber) return untagged;

    if(originalType.inPlace) {
        tagged.bytes = new uint8_t[untaggedSize + 1];
        memcpy(&tagged.bytes[1], &untagged.i, untaggedSize);
    }
    else if(originalType == typeString) {
        tagged.bytes = new uint8_t[sizeof(untagged.bytes)];
        memcpy(&tagged.bytes[1], &untagged, sizeof(untagged.bytes));
    }
    else {
        tagged.bytes = new uint8_t[untaggedSize + 1];
        memcpy(&tagged.bytes[1], untagged.bytes, untaggedSize);
    }

    tagged.bytes[0] = tag;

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
    }

    return typeAny;
}

Value detagValue(Value tagged) {
    Type type = getTagType(tagged.bytes[0]);
    Value untaggedTemp;
    untaggedTemp.bytes = &tagged.bytes[1];
    uint32_t untaggedSize = type.getSizeFn(untaggedTemp);
    Value untagged;

    if(type.inPlace) {
        memcpy(&untagged, &tagged.bytes[1], untaggedSize);
    }
    else if(type == typeString) {
         memcpy(&untagged, &tagged.bytes[1], sizeof(tagged.bytes));
    }
    else {
        untagged.bytes = new uint8_t[untaggedSize];
        memcpy(untagged.bytes, &tagged.bytes[1], untaggedSize);
    }

    return untagged;
}

Value newNullValue() {
    Value value;
    value.bytes = &emptyByte;
    return value;
}

Value newBoolValue(bool isTrue) {
    Value value;
    value.i = isTrue ? -1 : 0;
    return value;
}

Value newStringValue(const char* characters) {
    uint32_t length = strlen(characters);

    Value value;
    value.bytes = new uint8_t[4 + length];

    memcpy(value.bytes, &length, 4);
    memcpy(&value.bytes[4], characters, length);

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
    value.c = amount;
    return value;
}

Value newIntValue(int64_t amount) {
    Value value;
    value.i = amount;
    return value;
}

Value newFloatValue(float amount) {
    Value value;
    value.f = amount;
    return value;
}

bool getBool(Value value) {
    return value.i == 0 ? false : true;
}

char* getString(Value value) {
    uint32_t length;
    memcpy(&length, value.bytes, 4);

    char* result = new char[length + 1];
    memcpy(result, &value.bytes[4], length);
    result[length] = '\0';

    return result;
}

char getChar(Value value) {
    return value.c;
}

int64_t getInt(Value value) {
    return value.i;
}

float getFloat(Value value) {
    return value.f;
}

uint8_t* getBytes(Value value) {
    return value.bytes;
}

void printBool(Value value) {
    printf(value.i == 0 ? "false" : "true");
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

bool stringsMatchByChars(Value a, Value b) {
    if(a.bytes == NULL || b.bytes == NULL) {
        return a.bytes == NULL && b.bytes == NULL;
    }
    
    char* aValue = getString(a);
    char* bValue = getString(b);

    bool match = strcmp(aValue, bValue) == 0;

    delete[] aValue;
    delete[] bValue;

    return match;
}

uint32_t hashStringByChars(Value string) {
    uint32_t length;
    memcpy(&length, string.bytes, 4);

    return hash<uint8_t>(&string.bytes[4], length);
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