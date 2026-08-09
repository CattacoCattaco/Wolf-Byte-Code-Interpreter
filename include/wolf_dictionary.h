#ifndef wolf_dictionary_h
#define wolf_dictionary_h

#include <stdio.h>
#include <vector>

#include "wolf_common.h"
#include "wolf_memory_manager.h"
#include "wolf_math.h"

#define DICTIONARY_MAX_LOAD 0.5f

template<typename T> uint32_t hash(T* value, size_t byte_length) {
    uint32_t hash = 2166136261u;

    for(int i = 0; i < byte_length; i++) {
        hash ^= ((uint8_t*) value)[i];
        hash *= 16777619;
    }

    return hash;
}

template<typename T> uint32_t hash(T value) {
    size_t length = sizeof(value);

    return hash<T>(&value, length);
}

template<typename TKey, typename TValue> struct DictionaryEntry {
    TKey key;
    TValue value;
};

template<typename TKey, typename TValue> struct Dictionary {
    int count;
    int capacity;
    DictionaryEntry<TKey, TValue>* entries;
    bool (*keyMatchFunc)(TKey, TKey);
    bool (*valueMatchFunc)(TValue, TValue);
    uint32_t (*keyHashFunc)(TKey);
    TKey emptyKey;
    TValue emptyValue;
    TValue tombstoneValue;

    Dictionary<TKey, TValue>() {
        count = 0;
        capacity = 0;
        entries = nullptr;
        keyHashFunc = hash<TKey>;
    }

    DictionaryEntry<TKey, TValue>* findEntry(TKey key) {
        if(capacity == 0) {
            return nullptr;
        }

        uint32_t index = keyHashFunc(key) % capacity;

        DictionaryEntry<TKey, TValue>* tombstone = nullptr;

        for(int64_t i = 1; true; i++) {
            DictionaryEntry<TKey, TValue>* entry = &entries[index];
            if(keyMatchFunc(entry->key, emptyKey)) {
                if(valueMatchFunc(entry->value, emptyValue)) {
                    return tombstone == nullptr ? entry : tombstone;
                }
                else if(tombstone == nullptr) {
                    tombstone = entry;
                }
            }
            else if(keyMatchFunc(entry->key, key)) {
                return entry;
            }

            index += i * i;
            index %= capacity;
        }
    }

    void free() {
        FREE_ARRAY(DictionaryEntry<TKey COMMA TValue>, entries, capacity);
        count = 0;
        capacity = 0;
        entries = nullptr;
    }

    void set(TKey key, TValue value) {
        if(count + 1 > capacity * DICTIONARY_MAX_LOAD) {
            int newCapacity = GROW_CAPACITY(capacity, 32);
            adjustCapacity(newCapacity);
        }

        DictionaryEntry<TKey, TValue>* entry = findEntry(key);
        if(keyMatchFunc(entry->key, emptyKey) && valueMatchFunc(entry->value, emptyValue)) count++;

        entry->key = key;
        entry->value = value;
    }

    TValue get(TKey key, bool& success) {
        if(count == 0) {
            success = false;
            return emptyValue;
        }

        DictionaryEntry<TKey, TValue>* entry = findEntry(key);

        if(keyMatchFunc(entry->key, emptyKey)) {
            success = false;
            return emptyValue;
        }

        success = true;
        return entry->value;
    }

    void erase(TKey key, bool& success) {
        if(count == 0) {
            success = false;
            return;
        }

        DictionaryEntry<TKey, TValue>* entry = findEntry(key);
        if(entry == nullptr) {
            success = false;
            return;
        }

        entry->key = emptyKey;
        entry->value = tombstoneValue;
        success = true;
        return;
    }

    bool hasEntry(TKey key) {
        if(count == 0) return false;
        return !keyMatchFunc(findEntry(key)->key, emptyKey);
    }

    void adjustCapacity(int newCapacity) {
        DictionaryEntry<TKey, TValue>* newEntries = new DictionaryEntry<TKey, TValue>[newCapacity];
        for(int i = 0; i < newCapacity; i++) {
            newEntries[i] = {emptyKey, emptyValue};
        }

        Dictionary<TKey, TValue> newDict = Dictionary<TKey, TValue>();
        newDict.capacity = newCapacity;
        newDict.entries = newEntries;
        newDict.keyMatchFunc = keyMatchFunc;
        newDict.valueMatchFunc = valueMatchFunc;
        newDict.keyHashFunc = keyHashFunc;
        newDict.emptyKey = emptyKey;
        newDict.emptyValue = emptyValue;
        newDict.tombstoneValue = tombstoneValue;

        for(int i = 0; i < capacity; i++) {
            DictionaryEntry<TKey, TValue> oldEntry = entries[i];
            if(keyMatchFunc(oldEntry.key, emptyKey)) continue;

            DictionaryEntry<TKey, TValue>* newEntrySlot = newDict.findEntry(oldEntry.key);
            newEntrySlot->key = oldEntry.key;
            newEntrySlot->value = oldEntry.value;
            newDict.count += 1;
        }

        if(capacity > 0) {
            FREE_ARRAY(DictionaryEntry<TKey COMMA TValue>, entries, capacity);
        }

        capacity = newDict.capacity;
        count = newDict.count;
        entries = newDict.entries;
    }

    void appendDict(Dictionary<TKey, TValue> other) {
        for(int i = 0; i < other.capacity; i++) {
            DictionaryEntry<TKey, TValue> entry = other.entries[i];
            if(entry.key != other.emptyKey) {
                set(entry.key, entry.value);
            }
        }
    }
};

#endif