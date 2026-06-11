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
        strings.emptyKey.bytes = NULL;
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
            delete[] tempValue.bytes;
            entry->value++;
            return entry->key;
        }
        else {
            printf("Modified entry\n");
            entry->key = tempValue;
            entry->value = 1;
            strings.count++;
            printRefCounts();
            return tempValue;
        }
    }

    void removeReference(Value oldValue) {
        DictionaryEntry<Value, int64_t>* entry = strings.findEntry(oldValue);

        if(entry == NULL || entry->key.bytes == NULL) {
            printf("No entry found for %s\n", getString(oldValue));
            return;
        }

        printf("Entry key pointer: %d\n", entry->key.i);
        printf("Entry refcount: %d\n", entry->value);

        entry->value = entry->value - 1;
        printf("Decreased value\n");

        if(entry->value == 0) {
            printf("Erasing value\n");
            checkHeap();
            bool success;
            strings.erase(oldValue, success);
            delete[] oldValue.bytes;
        }
    }

    void free() {
        for(int i = 0; i < strings.capacity; i++) {
            DictionaryEntry<Value, int64_t> entry = strings.entries[i];
            if(entry.key.bytes != NULL) {
                delete[] entry.key.bytes;
            }
        }

        strings.free();
    }

    void printRefCounts() {
        printf("String reference counts:\n");
        if(strings.capacity == 0) {
            return;
        }

        for(int i = 0; i < strings.capacity; i++) {
            DictionaryEntry<Value, int64_t> entry = strings.entries[i];
            if(entry.key.bytes == NULL) {
                continue;
            }

            char* string = getString(entry.key);
            printf("%s: %d reference(s)\n", string, entry.value);
            delete[] string;
        }
    }
};

Value createString(const char* string, StringDeduplicator& stringDeduplicator);

#endif