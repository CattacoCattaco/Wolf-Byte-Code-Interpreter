#include "wolf_string_deduplicator.h"

Value createString(const char* string, StringDeduplicator& stringDeduplicator) {
    return stringDeduplicator.addReference(newStringValue(string));
}

Value getString(const char* string, StringDeduplicator& stringDeduplicator) {
    Value stringValue = stringDeduplicator.addReference(newStringValue(string));

    bool success = false;
    bool noString = false;
    if(stringDeduplicator.strings.get(stringValue, success) <= 1) {
        noString = true;
    }

    stringDeduplicator.removeReference(stringValue, 0);
    
    if(noString) {
        stringValue.object = nullptr;
    }

    return stringValue;
}