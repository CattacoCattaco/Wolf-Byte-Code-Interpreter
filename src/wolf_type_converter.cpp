#include "wolf_math.h"
#include "wolf_string_deduplicator.h"
#include "wolf_type_converter.h"

const uint8_t FLOAT_STRING_DIGITS = 8;

char* toString(char value) {
    return new char[2]{value, '\0'};
}

char* reverseString(char* in) {
    size_t length = strlen(in);
    char* out = new char[length + 1];

    for(int i = 0; i < length; i++) {
        out[i] = in[length - i - 1];
    }
    out[length] = '\0';

    delete[] in;

    return out;
}

char* toString(int64_t value, uint8_t min_digits = 0) {
    bool isNegative = value < 0;

    uint8_t digits;
    if(isNegative) {
        value = -value;
        digits = log<int64_t>(10, value) + 2;
    }
    else {
        digits = max<int64_t>(log<int64_t>(10, value) + 1, 1);
    }
    digits = digits < min_digits ? min_digits : digits;

    char* string = new char[digits + 1];

    uint8_t digit = 0;
    while (value > 0) {
        string[digit] = value % 10 + '0';
        value /= 10;
        digit++;
    }
    while(digit < digits) {
        string[digit] = '0';
        digit++;
    }
    if(isNegative) {
        string[digits - 1] = '-';
    }
    string[digits] = '\0';

    return reverseString(string);
}

char* toString(float value, uint8_t minDigits = FLOAT_STRING_DIGITS) {
    bool isNegative = value < 0;

    int64_t intPortion = static_cast<int64_t>(value);
    int64_t intDigits;
    if(isNegative) {
        intDigits = log<int64_t>(10, -intPortion) + 2;
    }
    else {
        intDigits = max<int64_t>(log<int64_t>(10, intPortion) + 1, 1);
    }

    char* string;

    if(intDigits < minDigits) {
        float fracValue = value - intPortion;
        if(isNegative) {
            fracValue = -fracValue;
        }
        int64_t fracDigits = (minDigits - intDigits);
        int64_t fracPortion = static_cast<int64_t>(fracValue * pow(10, fracDigits));
        if(fracPortion == 0) {
            fracDigits = 1;
        }
        string = new char[intDigits + fracDigits + 2];
        
        char* intString = toString(intPortion);
        char* fracString = toString(fracPortion, fracDigits);

        for(int i = 0; i < intDigits; i++) {
            string[i] = intString[i];
        }
        string[intDigits] = '.';
        for(int i = 0; i < fracDigits; i++) {
            string[i + intDigits + 1] = fracString[i];
        }
        string[fracDigits + intDigits + 1] = '\0';

        delete[] intString;
        delete[] fracString;
    }
    else {
        string = toString(intPortion);
    }

    return string;
}

Value convertType(uint8_t oldTypeTag, uint8_t newTypeTag, Value oldValue,
        StringDeduplicator& stringDeduplicator) {
    if(oldTypeTag == newTypeTag) {
        return oldValue;
    }

    switch(oldTypeTag) {
        case TAG_NULLABLE: {
            switch(newTypeTag) {
                case TAG_BOOL: {
                    return newBoolValue(false);
                }
                case TAG_STRING: {
                    return createString("null", stringDeduplicator);
                }
            }
        }
        case TAG_BOOL: {
            bool value = getBool(oldValue);

            switch(newTypeTag) {
                case TAG_STRING: {
                    return createString(value ? "true" : "false", stringDeduplicator);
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
        case TAG_STRING: {
            switch(newTypeTag) {
                case TAG_BOOL: {
                    Value newValue = newBoolValue(oldValue.object != nullptr);
                    return newValue;
                }
            }
        }
        case TAG_CALLABLE: {
            Callable* callable = (Callable*) oldValue.object;

            switch(newTypeTag) {
                case TAG_STRING: {
                    if(callable->name != nullptr) {
                        char buffer[50];
                        sprintf(buffer, "<Callable '%s'>", getString(Value(callable->name)));
                        return createString(buffer, stringDeduplicator);
                    }
                    else {
                        return createString("<Callable (Lambda)>", stringDeduplicator);
                    }
                }
                case TAG_BOOL: {
                    return Value(callable == nullptr ? 0LL : -1LL);
                }
            }
        }
        case TAG_CLASS_DEF: {
            ClassTypeDef* classDef = (ClassTypeDef*) oldValue.object;

            switch(newTypeTag) {
                case TAG_STRING: {
                    return createString("<User Defined Class Type>", stringDeduplicator);
                }
                case TAG_BOOL: {
                    return Value(classDef == nullptr ? 0LL : -1LL);
                }
            }
        }
        case TAG_USER_DEFINED_CLASS: {
            ClassInstance* classInstance = (ClassInstance*) oldValue.object;

            switch(newTypeTag) {
                case TAG_STRING: {
                    char buffer[50];
                    sprintf(buffer, "<Instance of class %s>", classInstance->type->name);
                    return createString("<User Defined Class Type>", stringDeduplicator);
                }
                case TAG_BOOL: {
                    return Value(classInstance == nullptr ? 0LL : -1LL);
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
                case TAG_STRING: {
                    char* string = toString(value);
                    Value stringValue = createString(string, stringDeduplicator);
                    delete[] string;
                    return stringValue;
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
                case TAG_STRING: {
                    char* string = toString(value);
                    Value stringValue = createString(string, stringDeduplicator);
                    delete[] string;
                    return stringValue;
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
                case TAG_STRING: {
                    char* string = toString(value);
                    Value stringValue = createString(string, stringDeduplicator);
                    delete[] string;
                    return stringValue;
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

bool canConvertImplicit(uint8_t oldTypeTag, uint8_t newTypeTag) {
    if(oldTypeTag == newTypeTag || newTypeTag == TAG_ANY) {
        return true;
    }

    switch(oldTypeTag) {
        case TAG_VOID: {
            return false;
        }
        case TAG_ANY: {
            return true;
        }
        case TAG_NULLABLE: {
            switch (newTypeTag) {
                default: {
                    return false;
                }
            }
        }
        case TAG_BOOL: {
            switch (newTypeTag) {
                default: {
                    return false;
                }
            }
        }
        case TAG_STRING: {
            switch (newTypeTag) {
                default: {
                    return false;
                }
            }
        }
        case TAG_NUMBER: {
            switch (newTypeTag) {
                case TAG_CHAR:
                case TAG_INT:
                case TAG_FLOAT: {
                    return true;
                }
                default: {
                    return false;
                }
            }
        }
        case TAG_CHAR: {
            switch (newTypeTag) {
                case TAG_NUMBER:
                case TAG_INT:
                case TAG_FLOAT: {
                    return true;
                }
                default: {
                    return false;
                }
            }
        }
        case TAG_INT: {
            switch (newTypeTag) {
                case TAG_NUMBER:
                case TAG_CHAR:
                case TAG_FLOAT: {
                    return true;
                }
                default: {
                    return false;
                }
            }
        }
        case TAG_FLOAT: {
            switch (newTypeTag) {
                case TAG_NUMBER:
                case TAG_CHAR:
                case TAG_INT: {
                    return true;
                }
                default: {
                    return false;
                }
            }
        }
    }

    return false;
}

bool canConvertExplicit(uint8_t oldTypeTag, uint8_t newTypeTag) {
    if(oldTypeTag == newTypeTag || newTypeTag == TAG_ANY) {
        return true;
    }

    switch(oldTypeTag) {
        case TAG_VOID: {
            return false;
        }
        case TAG_ANY: {
            return true;
        }
        case TAG_NULLABLE: {
            switch(newTypeTag) {
                case TAG_BOOL:
                case TAG_STRING: {
                    return true;
                }
                default: {
                    return false;
                }
            }
        }
        case TAG_BOOL: {
            switch(newTypeTag) {
                case TAG_STRING:
                case TAG_NUMBER:
                case TAG_CHAR:
                case TAG_INT:
                case TAG_FLOAT: {
                    return true;
                }
                default: {
                    return false;
                }
            }
        }
        case TAG_STRING: {
            switch(newTypeTag) {
                case TAG_BOOL: {
                    return true;
                }
                default: {
                    return false;
                }
            }
        }
        case TAG_CALLABLE: {
            switch(newTypeTag) {
                case TAG_BOOL:
                case TAG_STRING: {
                    return true;
                }
                default: {
                    return false;
                }
            }
        }
        case TAG_CLASS_DEF: {
            switch(newTypeTag) {
                case TAG_BOOL:
                case TAG_STRING: {
                    return true;
                }
                default: {
                    return false;
                }
            }
        }
        case TAG_USER_DEFINED_CLASS: {
            switch(newTypeTag) {
                case TAG_BOOL:
                case TAG_STRING: {
                    return true;
                }
                default: {
                    return false;
                }
            }
        }
        case TAG_NUMBER: {
            switch(newTypeTag) {
                case TAG_BOOL:
                case TAG_STRING:
                case TAG_CHAR:
                case TAG_INT:
                case TAG_FLOAT: {
                    return true;
                }
                default: {
                    return false;
                }
            }
        }
        case TAG_CHAR: {
            switch(newTypeTag) {
                case TAG_BOOL:
                case TAG_STRING:
                case TAG_NUMBER:
                case TAG_INT:
                case TAG_FLOAT: {
                    return true;
                }
                default: {
                    return false;
                }
            }
        }
        case TAG_INT: {
            switch(newTypeTag) {
                case TAG_BOOL:
                case TAG_STRING:
                case TAG_NUMBER:
                case TAG_CHAR:
                case TAG_FLOAT: {
                    return true;
                }
                default: {
                    return false;
                }
            }
        }
        case TAG_FLOAT: {
            switch(newTypeTag) {
                case TAG_BOOL:
                case TAG_STRING:
                case TAG_NUMBER:
                case TAG_CHAR:
                case TAG_INT: {
                    return true;
                }
                default: {
                    return false;
                }
            }
        }
    }

    return false;
}