#include <cstring>
#include <stdio.h>
#include <stdlib.h>

#include "wolf_value.h"
#include "wolf_memory_manager.h"

uint8_t emptyByte = 0;

Type typeVoid = {
    .name = "void",
    .inherits = nullptr,
};

Type typeConst = {
    .name = "const",
    .inherits = nullptr,
    .typeParamCount = 1
};

Type typeAny = {
    .name = "any",
    .inherits = nullptr,
};

Type typeError = {
    .name = "error",
    .inherits = &typeAny,
};

Type typeNullable = {
    .name = "nullable",
    .inherits = &typeAny,
};

Type typeCallable = {
    .name = "Callable",
    .inherits = &typeNullable,
    .typeParamCount = -1,
};

Type typeClassTypeDef = {
    .name = "ClassTypeDef",
    .inherits = &typeNullable,
};

Type typeUserDefinedClass = {
    .name = "UserClass",
    .inherits = &typeNullable,
};

Type typeBool = {
    .name = "bool",
    .inherits = &typeAny,
    .inPlace = true,
};

Type typeString = {
    .name = "string",
    .inherits = &typeAny,
};

Type typeNumber = {
    .name = "num",
    .inherits = &typeAny,
};

Type typeChar = {
    .name = "char",
    .inherits = &typeNumber,
    .inPlace = true,
};

Type typeInt = {
    .name = "int",
    .inherits = &typeNumber,
    .inPlace = true,
};

Type typeFloat = {
    .name = "float",
    .inherits = &typeNumber,
    .inPlace = true,
};

vector<Type*> userDefinedClassTypes = {};

String::String() {
    length = 0;
    chars = nullptr;
    type = &typeString;
}

String::String(size_t newLength, char* newChars) {
    length = newLength;
    chars = newChars;
    type = &typeString;
}

WolfCallable::WolfCallable(Type* newReturnType, vector<Type*> newParamTypes, String* newName,
        Chunk* newChunk, vector<int64_t> newFrozenVars, vector<uint64_t> newFrozenObjectAddresses,
        ClassInstance* newFrozenClassInstance)  {
    returnType = newReturnType;
    paramTypes = newParamTypes;
    name = newName;
    callableType = WOLF_CALLABLE;
    chunk = newChunk;
    frozenVars = newFrozenVars;
    frozenObjectAddresses = newFrozenObjectAddresses;
    frozenClassInstance = newFrozenClassInstance;

    vector<Type*> typeParams = {returnType};
    for(int i = 0; i < paramTypes.size(); i++) {
        typeParams.push_back(paramTypes[i]);
    }
    type = createOrGetVariation(&typeCallable, typeParams);
}

NativeCallable::NativeCallable(Type* newReturnType, vector<Type*> newParamTypes, String* newName,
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

ClassTypeDef::ClassTypeDef(String* newName, vector<Type*> newVarTypes, vector<String*> newVarNames,
        vector<WolfCallable*> newFunctionDefinitions, WolfCallable* newInitializer) {
    type = &typeClassTypeDef;
    name = newName;
    varTypes = newVarTypes;
    varNames = newVarNames;
    functionDefinitions = newFunctionDefinitions;
    initializer = newInitializer;
}

ClassInstance::ClassInstance(Type* newType, vector<Value> newVarValues) {
    type = newType;
    classDef = newType->classDef;
    varValues = newVarValues;
}

uint32_t getStringLength(Value value) {
    String* string = (String*) value.object;

    return string->length;
}

uint8_t getTypeTag(Type* type) {
    if(type->isInstanceOf(&typeConst)) {
        return getTypeTag(type->typeParams[0]);
    }

    if(type == &typeError) return TAG_ERROR;
    if(type == &typeVoid) return TAG_VOID;
    if(type->isInstanceOf(&typeCallable)) return TAG_CALLABLE;
    if(type == &typeClassTypeDef) return TAG_CLASS_DEF;
    if(type->isInstanceOf(&typeUserDefinedClass)) return TAG_USER_DEFINED_CLASS;
    if(type == &typeAny) return TAG_ANY;
    if(type == &typeNullable) return TAG_NULLABLE;
    if(type == &typeBool) return TAG_BOOL;
    if(type == &typeString) return TAG_STRING;
    if(type == &typeNumber) return TAG_NUMBER;
    if(type == &typeChar) return TAG_CHAR;
    if(type == &typeInt) return TAG_INT;
    if(type == &typeFloat) return TAG_FLOAT;

    return TAG_NONE;
}

Value tagValue(Type* originalType, Value untagged) {
    if(originalType == &typeAny || originalType == &typeNumber) return untagged;

    TaggedValue* taggedValue = new TaggedValue(originalType, untagged);

    return Value((Object*) taggedValue);
}

Type* getTagType(uint8_t tag) {
    switch(tag) {
        case TAG_ERROR: return &typeError;
        case TAG_VOID: return &typeVoid;
        case TAG_CALLABLE: return &typeCallable;
        case TAG_CLASS_DEF: return &typeClassTypeDef;
        case TAG_USER_DEFINED_CLASS: return &typeUserDefinedClass;
        case TAG_ANY: return &typeAny;
        case TAG_NULLABLE: return &typeNullable;
        case TAG_BOOL: return &typeBool;
        case TAG_STRING: return &typeString;
        case TAG_NUMBER: return &typeNumber;
        case TAG_CHAR: return &typeChar;
        case TAG_INT: return &typeInt;
        case TAG_FLOAT: return &typeFloat;
    }

    return &typeError;
}

Value detagValue(Value tagged) {
    TaggedValue* taggedValue = (TaggedValue*) tagged.object;

    return taggedValue->value;
}

Value newNullValue() {
    return Value(0LL);
}

Value newBoolValue(bool isTrue) {
    Value value;
    value.i = isTrue ? -1 : 0;
    return value;
}

Value newStringValue(const char* characters) {
    size_t length = strlen(characters);

    char* chars = new char[length];
    for(int i = 0; i < length; i++) {
        chars[i] = characters[i];
    }

    Value value;
    value.object = new String(length, chars);
    return value;
}

Value newNumberValue(const char* source) {
    if(strstr(source, ".") == NULL) {
        return newIntValue(_strtoi64(source, nullptr, 10));
    }
    else {
        return newFloatValue(strtof(source, nullptr));
    }
}

Value newNumberValueAsNum(const char* source) {
    if(strstr(source, ".") == NULL) {
        Value intValue = newIntValue(_strtoi64(source, nullptr, 10));
        return tagValue(&typeInt, intValue);
    }
    else {
        Value floatValue = newFloatValue(strtof(source, nullptr));
        return tagValue(&typeFloat, floatValue);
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
    if(value.object == nullptr) {
        return new char[1]{'\0'};
    }

    String* string = (String*) value.object;

    size_t length = string->length;

    char* result = new char[length + 1];
    for(int i = 0; i < length; i++) {
        result[i] = string->chars[i];
    }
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

void printObject(Value value) {
    if(value.object->type == &typeString) {
        printf(getString(value));
    }
    else if(value.object->type->isInstanceOf(&typeCallable)) {
        String* name = ((Callable*) value.object)->name;
        if (name != nullptr) printf("<Callable '%s'>", getString(Value(name)));
        else printf("<Callable (Lambda)>");
    }
    else if(value.object->type == &typeAny || value.object->type == &typeNumber) {
        printf("<Tagged Value>");
    }
    else if(value.object->type == &typeClassTypeDef) {
        printf("<User Defined Class Type>");
    }
    else if(value.object->type->isInstanceOf(&typeUserDefinedClass)) {
        printf("<Instance of class %s>", value.object->type->name);
    }
}

bool stringsMatchByChars(Value a, Value b) {
    if(a.object == nullptr || b.object == nullptr) {
        return a.object == nullptr && b.object == nullptr;
    }
    
    char* aValue = getString(a);
    char* bValue = getString(b);

    bool match = strcmp(aValue, bValue) == 0;

    delete[] aValue;
    delete[] bValue;

    return match;
}

uint32_t hashStringByChars(Value stringValue) {
    String* string = (String*) stringValue.object;

    size_t length = string->length;

    return hash<char>(string->chars, length);
}

Type* getSurperiorNumberType(Type* a, Type* b) {
    if(a == &typeAny || b == &typeAny) return &typeAny;
    if(a == &typeNumber || b == &typeNumber) return &typeNumber;
    if(a == &typeFloat || b == &typeFloat) return &typeFloat;
    if(a == &typeInt || b == &typeInt) return &typeInt;
    return &typeChar;
}

Type* createOrGetVariation(Type* generic, vector<Type*> typeParams) {
    if(typeParams.size() > generic->typeParamCount && generic->typeParamCount > 0) {
        Type* errorType = new Type();
        errorType->name = "Too many type parameters";
        errorType->inherits = &typeError;
        return errorType;
    }
    else if(typeParams.size() < abs(generic->typeParamCount)) {
        Type* errorType = new Type();
        errorType->name = "Too few type parameters";
        errorType->inherits = &typeError;
        return errorType;
    }

    for(int i = 0; i < generic->variations.size(); i++) {
        Type* variation = generic->variations[i];

        if(variation->typeParams.size() != typeParams.size()) {
            continue;
        }

        bool isMatch = true;

        for(int j = 0; j < variation->typeParams.size(); j++) {
            if(variation->typeParams[j] != typeParams[j]) {
                isMatch = false;
                break;
            }
        }

        if(isMatch) {
            return variation;
        }
    }

    Type* variation = new Type();
    variation->inherits = generic;
    variation->inPlace = false;
    variation->typeParamCount = typeParams.size();
    variation->typeParams = typeParams;

    if(generic == &typeConst) {
        variation->inPlace = typeParams[0]->inPlace;
    }

    int nameLength = strlen(generic->name);
    for(int i = 0; i < typeParams.size(); i++) {
        nameLength += strlen(typeParams[i]->name);
    }

    char* variationName = new char[nameLength + 1];

    int currentChar = 0;
    int segmentLength = strlen(generic->name);

    memcpy(variationName, generic->name, segmentLength);

    currentChar += segmentLength;
    variationName[currentChar] = '{';
    currentChar += 1;

    for(int i = 0; i < typeParams.size(); i++) {
        segmentLength = strlen(typeParams[i]->name);
        memcpy(&variationName[currentChar], typeParams[i]->name, segmentLength);
        currentChar += segmentLength;

        variationName[currentChar] = ',';
        currentChar += 1;
        variationName[currentChar] = ' ';
        currentChar += 1;
    }

    currentChar -= 2;
    variationName[currentChar] = '}';
    currentChar += 1;
    variationName[currentChar] = '\0';

    variation->name = variationName;
    
    generic->variations.push_back(variation);

    return variation;
}