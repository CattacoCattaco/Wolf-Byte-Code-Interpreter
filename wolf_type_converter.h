#ifndef wolf_type_converter_h
#define wolf_type_converter_h

#include "wolf_value.h"

Value convertType(uint8_t oldTypeTag, uint8_t newTypeTag, Value oldValue, bool dereference,
        StringDeduplicator& stringDeduplicator);

bool canConvertImplicit(uint8_t oldTypeTag, uint8_t newTypeTag);
bool canConvertExplicit(uint8_t oldTypeTag, uint8_t newTypeTag);

#endif