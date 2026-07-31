#ifndef wolf_value_h
#define wolf_value_h

#include <cstring>

#include "wolf_common.h"
#include "wolf_dictionary.h"

extern uint8_t emptyByte;

typedef enum {
    TAG_NONE,
    TAG_CALLABLE,
    TAG_NULLABLE,
    TAG_BOOL,
    TAG_STRING,
    TAG_CHAR,
    TAG_INT,
    TAG_FLOAT,
    TAG_NUMBER, // Only used for conversion
    TAG_ANY, // Only used for conversion
    TAG_VOID, // Only used for conversion
    TAG_ERROR, // Only used for conversion
} TypeTag;

struct Chunk;
struct Type;
struct VM;

struct Object {
    Type* type;
    bool marked = false;
    Object* next;
};

struct TaggedValue {
    Type* tagType;
    Value value;

    TaggedValue(Type* newTagType, Value newValue) {
        tagType = newTagType;
        value = newValue;
    }
};

struct String: Object {
    int64_t length;
    char* chars;

    String() {
        length = 0;
        chars = nullptr;
    }

    String(int64_t newLength, char* newChars) {
        length = newLength;
        chars = newChars;
    }
};

typedef enum {
    WOLF_CALLABLE,
    NATIVE_CALLABLE
} CallableType;

struct Callable: Object {
    Type* returnType;
    vector<Type*> paramTypes;
    String* name;
    CallableType callableType;
};

struct WolfCallable: Callable {
    Chunk* chunk;
    vector<int64_t> frozenVars;
    vector<uint64_t> frozenObjectAddresses;

    WolfCallable(Type* newReturnType, vector<Type*> newParamTypes, String* newName,
            Chunk* newChunk, vector<int64_t> newFrozenVars, vector<uint64_t> newFrozenObjectAddresses) {
        returnType = newReturnType;
        paramTypes = newParamTypes;
        name = newName;
        callableType = WOLF_CALLABLE;
        chunk = newChunk;
        frozenVars = newFrozenVars;
        frozenObjectAddresses = newFrozenObjectAddresses;

        vector<Type*> typeParams = {returnType};
        for(int i = 0; i < paramTypes.size(); i++) {
            typeParams.push_back(paramTypes[i]);
        }
        type = createOrGetVariation(&typeCallable, typeParams);
    }
};

typedef void (*NativeCallableDef)(VM*);

struct NativeCallable: Callable {
    NativeCallableDef definition;

    NativeCallable(Type* newReturnType, vector<Type*> newParamTypes, String* newName,
            NativeCallableDef newDefinition) {
        returnType = newReturnType;
        paramTypes = newParamTypes;
        name = newName;
        callableType = NATIVE_CALLABLE;
        definition = newDefinition;

        vector<Type*> typeParams = {returnType};
        for(int i = 0; i < paramTypes.size(); i++) {
            typeParams.push_back(paramTypes[i]);
        }
        type = createOrGetVariation(&typeCallable, typeParams);
    }
};

union Value {
    char c;
    int64_t i;
    float f;
    Object* object;

    Value() {
        i = 0;
    }

    Value(char newC) {
        c = newC;
    }

    Value(int64_t newI) {
        i = newI;
    }

    Value(float newF) {
        f = newF;
    }

    Value(Object* newObject) {
        object = newObject;
    }
};

struct Type {
    const char* name = "";
    Type* inherits = nullptr;
    bool inPlace = false;
    int8_t typeParamCount = 0;
    vector<Type*> typeParams = {};
    vector<Type*> variations = {};

    bool operator==(Type other) {
        return strcmp(name, other.name) == 0;
    }

    bool operator!=(Type other) {
        return strcmp(name, other.name) != 0;
    }

    bool isInstanceOf(Type* other) {
        if(other == this) return true;

        if(!inherits) return false;

        return inherits->isInstanceOf(other);
    }

    bool couldBeInstanceOf(Type* other) {
        return isInstanceOf(other) or other->isInstanceOf(this);
    }

    Type* lca(Type* other) {
        if(isInstanceOf(other)) return other;
        if(other->isInstanceOf(this)) return this;

        return inherits->lca(other);
    }
};

extern Type typeVoid;
extern Type typeConst;
extern Type typeAny;
extern Type typeError;
extern Type typeNullable;
extern Type typeCallable;
extern Type typeBool;
extern Type typeString;
extern Type typeNumber;
extern Type typeChar;
extern Type typeInt;
extern Type typeFloat;

uint32_t getTaggedValueSize(Value value);
uint32_t getErrorSize(Value value);
uint32_t getNullableSize(Value value);
uint32_t getCallableSize(Value value);
uint32_t getBoolSize(Value value);
uint32_t getStringSize(Value value);
uint32_t getCharSize(Value value);
uint32_t getIntSize(Value value);
uint32_t getFloatSize(Value value);

uint8_t getTypeTag(Type* type);
Value tagValue(Type* originalType, Value untagged);
Type* getTagType(uint8_t tag);
Value detagValue(Value tagged);

Value newNullValue();
Value newBoolValue(bool isTrue);
Value newStringValue(const char* string);
Value newNumberValue(const char* source);
Value newNumberValueAsNum(const char* source);
Value newCharValue(char value);
Value newIntValue(int64_t value);
Value newFloatValue(float value);

bool getBool(Value value);
char* getString(Value value);
char getChar(Value value);
int64_t getInt(Value value);
float getFloat(Value value);
uint8_t* getBytes(Value value);

void printBool(Value value);
void printChar(Value value);
void printInt(Value value);
void printFloat(Value value);

bool stringsMatchByChars(Value a, Value b);
uint32_t hashStringByChars(Value string);

Type* getSurperiorNumberType(Type* a, Type* b);

Type* createOrGetVariation(Type* generic, vector<Type*> typeParams);

#endif