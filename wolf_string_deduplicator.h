#ifndef wolf_string_deduplicator_h
#define wolf_string_deduplicator_h

#include "wolf_dictionary.h"
#include "wolf_value.h"

struct StringDeduplicator {
    Dictionary<Value, int64_t> strings;

    StringDeduplicator() {
        strings = Dictionary<Value, int64_t>();
        strings.keyMatchFunc = stringsMatchByChars;
        strings.valueMatchFunc = [](int64_t a, int64_t b){return a == b;};
        strings.keyHashFunc = hashStringByChars;
        strings.emptyKey.object = nullptr;
        strings.emptyValue = 0;
        strings.tombstoneValue = -1;
    }

    Value addReference(Value tempValue) {
        if(strings.count + 1 > strings.capacity * DICTIONARY_MAX_LOAD) {
            int newCapacity = GROW_CAPACITY(strings.capacity, 32);
            strings.adjustCapacity(newCapacity);
        }

        DictionaryEntry<Value, int64_t>* entry = strings.findEntry(tempValue);

        if(stringsMatchByChars(entry->key, tempValue)) {
            if(tempValue.object != entry->key.object) {
                delete (String*) tempValue.object;
            }
            entry->value++;
            return entry->key;
        }
        else {
            entry->key = tempValue;
            entry->value = 1;
            strings.count++;

            registerObject(tempValue.object);

            return tempValue;
        }
    }

    int64_t& getRefCount(Value tempValue) {
        return strings.findEntry(tempValue)->value;
    }

    void removeReference(Value oldValue, int64_t removeAt) {
        DictionaryEntry<Value, int64_t>* entry = strings.findEntry(oldValue);

        if(entry == nullptr || entry->key.object == nullptr) {
            return;
        }

        entry->value = entry->value - 1;

        if(entry->value <= removeAt) {
            printf("Deleting string %s\n", getString(oldValue));
            delete (String*) entry->key.object;
            entry->key.object = nullptr;
            entry->value = strings.tombstoneValue;
        }
    }

    void free() {
        for(int i = 0; i < strings.capacity; i++) {
            DictionaryEntry<Value, int64_t> entry = strings.entries[i];
            if(entry.key.object != nullptr) {
                delete (String*) entry.key.object;
            }
        }

        strings.free();
    }

    void printRefCounts() {
        printf("String reference counts:\n");
        if(strings.capacity == 0 || strings.count == 0) {
            return;
        }

        for(int i = 0; i < strings.capacity; i++) {
            DictionaryEntry<Value, int64_t> entry = strings.entries[i];
            if(entry.key.object == nullptr) {
                continue;
            }

            char* string = getString(entry.key);
            printf("%s: %d reference(s)\n", string, entry.value);
            delete[] string;
        }

        printf("Done with refcounts\n");
    }
};

Value createString(const char* string, StringDeduplicator& stringDeduplicator);
Value getString(const char* string, StringDeduplicator& stringDeduplicator);

#endif