#include "wolf_string_deduplicator.h"

Value createString(const char* string, StringDeduplicator& stringDeduplicator) {
    printf("Creating string value for %s\n", string);
    return stringDeduplicator.addReference(newStringValue(string));
}