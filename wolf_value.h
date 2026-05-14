#ifndef wolf_value_h
#define wolf_value_h

#include "wolf_common.h"

extern uint8_t emptyByte;
extern uint8_t trueByte;

struct Type {
    Type* inherits = NULL;
    uint8_t* defaultValue = &emptyByte;

    bool operator==(Type other) {
        return inherits == other.inherits && defaultValue == other.defaultValue;
    }

    bool isInstanceOf(Type other) {
        if(other == *this) return true;

        if(!inherits) return false;

        return inherits->isInstanceOf(other);
    }

    bool couldBeInstanceOf(Type other) {
        return isInstanceOf(other) or other.isInstanceOf(*this);
    }
};

extern Type typeAny;
extern Type typeNullable;
extern Type typeBool;
extern Type typeNumber;
extern Type typeChar;
extern Type typeInt;
extern Type typeFloat;

typedef uint8_t* Value;

Value newNullValue();
Value newBoolValue(bool isTrue);
Value newNumberValue(const char* source, int length);
Value newNumberValue(Value subtypeValue);
Value newCharValue(char value);
Value newIntValue(int64_t value);
Value newFloatValue(float value);

char getChar(Value value);
int64_t getInt(Value value);
float getFloat(Value value);

void printInt(Value value);

#endif