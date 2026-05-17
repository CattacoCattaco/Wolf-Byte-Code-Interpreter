#ifndef wolf_value_h
#define wolf_value_h

#include <cstring>

#include "wolf_common.h"

extern uint8_t emptyByte;
extern uint8_t trueByte;

typedef enum {
    NUMBER_CHAR,
    NUMBER_INT,
    NUMBER_FLOAT,
} NumberType;

struct Type {
    const char* name = "";
    Type* inherits = NULL;
    uint8_t* defaultValue = &emptyByte;

    bool operator==(Type other) {
        return strcmp(name, other.name) == 0;
    }

    bool operator!=(Type other) {
        return strcmp(name, other.name) != 0;
    }

    bool isInstanceOf(Type other) {
        if(other == *this) return true;

        if(!inherits) return false;

        return inherits->isInstanceOf(other);
    }

    bool couldBeInstanceOf(Type other) {
        return isInstanceOf(other) or other.isInstanceOf(*this);
    }

    Type lca(Type other) {
        if(isInstanceOf(other)) return other;
        if(other.isInstanceOf(*this)) return *this;

        return inherits->lca(other);
    }
};

extern Type typeAny;
extern Type typeError;
extern Type typeNullable;
extern Type typeBool;
extern Type typeNumber;
extern Type typeChar;
extern Type typeInt;
extern Type typeFloat;

typedef uint8_t* Value;

Value newNullValue();
Value newBoolValue(bool isTrue);
Value newNumberValue(const char* source);
Value newNumberValueAsNum(const char* source);
Value newNumberValueFromChar(Value charValue);
Value newNumberValueFromInt(Value charValue);
Value newNumberValueFromFloat(Value charValue);
Value newCharValue(char value);
Value newIntValue(int64_t value);
Value newFloatValue(float value);

char getChar(Value value);
int64_t getInt(Value value);
float getFloat(Value value);

void printChar(Value value);
void printInt(Value value);
void printFloat(Value value);

Type getSurperiorNumberType(Type a, Type b);

#endif