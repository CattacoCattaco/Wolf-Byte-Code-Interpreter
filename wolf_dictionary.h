#ifndef wolf_dictionary_h
#define wolf_dictionary_h

#include "wolf_memory_manager.h"

#define DICTIONARY_MAX_LOAD 0.5f

template<typename T> uint32_t hash(T value);

template<typename TKey, typename TValue> struct Dictionary {
    int count;
    int capacity;
    DictionaryEntry<TKey, TValue>* entries;
    bool (*keyMatchFunc)(TKey, TKey);
    TKey emptyKey;
    TValue emptyValue;
    TValue tombstoneKey;

    Dictionary<TKey, TValue>() {
        count = 0;
        capacity = 0;
        entries = NULL;
    }

    void free() {
        FREE_ARRAY((DictionaryEntry<TKey, TValue>), entries, capacity);
        count = 0;
        capacity = 0;
        entries = NULL;
    }

    void set(TKey key, TValue value) {
        if(count + 1 > capacity + DICTIONARY_MAX_LOAD) {
            int newCapacity = GROW_CAPACITY(capacity, 8);
            adjustCapacity(newCapacity);
        }

        DictionaryEntry<TKey, TValue>* entry = findEntry(key);
        if(entry->key == emptyKey && entry->value == emptyValue) count++;

        entry->key = key;
        entry->value = value;
    }

    TValue get(TKey key, bool* success) {
        if(count == 0) {
            success = false;
            return emptyValue;
        }

        DictionaryEntry<TKey, TValue>* entry = findEntry(key);

        if(entry->key == emptyKey) {
            success = false;
            return emptyValue;
        }

        success = true;
        return entry->value;
    }

    void erase(TKey key, bool* success) {
        if(count == 0) {
            success = false;
            return;
        }

        DictionaryEntry<TKey, TValue>* entry = findEntry(key);
        if(entry == NULL) {
            success = false;
            return;
        }

        entry->key = emptyKey;
        entry->value = tombstoneKey;
        success = true;
        return;
    }

    bool hasEntry() {
        if(count == 0) return false;
        return findEntry(key) != NULL;
    }

    DictionaryEntry* findEntry(TKey key) {
        uint32_t index = hash(key) % capacity;

        DictionaryEntry<TKey, TValue>* tombstone = NULL;

        for(int i = 1; true; i++) {
            DictionaryEntry<TKey, TValue>* entry = &entries[index];
            if(entry->key == emptyKey) {
                if(entry->value == emptyValue) {
                    return tombstone == NULL ? entry : tombstone;
                }
                else if(tombstone == NULL) {
                    tombstone = entry;
                }
            }
            else if(keyMatchFunc(entry->key, key)) {
                return entry;
            }

            index += pow(i, 2);
            index %= count;
        }
    }

    void adjustCapacity(int newCapacity) {
        DictionaryEntry<TKey, TValue>* newEntries = ALLOCATE((DictionaryEntry<TKey, TValue>), capacity);
        for(int i = 0; i < newCapacity; i++) {
            entries[i].key = emptyKey;
            entries[i].value = emptyValue;
        }

        Dictionary<TKey, TValue> newDict = Dictionary<TKey, TValue>();
        newDict.capacity = newCapacity;
        newDict.entries = newEntries;

        for(int i = 0; i < capacity; i++) {
            DictionaryEntry<TKey, TValue> oldEntry = entries[i];
            if(oldEntry.key == emptyKey) continue;

            DictionaryEntry<TKey, TValue>* newEntrySlot = newDict.findEntry(oldEntry.key);
            newEntrySlot.key = oldEntry.key;
            newEntrySlot.value = oldEntry.value;
        }

        FREE_ARRAY((DictionaryEntry<TKey, TValue>), entries, count);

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

template<typename TKey, typename TValue> struct DictionaryEntry {
    TKey key;
    TValue value;
};

#endif