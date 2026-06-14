#include "wolf_string_deduplicator.h"

Value createString(const char* string, StringDeduplicator& stringDeduplicator) {
    return stringDeduplicator.addReference(newStringValue(string));
}