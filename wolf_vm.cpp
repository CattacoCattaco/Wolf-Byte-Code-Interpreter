#include "wolf_common.h"
#include "wolf_chunk.h"
#include "wolf_debugger.h"
#include "wolf_vm.h"
#include "wolf_value.h"
#include "wolf_compiler.h"

VM vm;

VM& getVM() {
    return vm;
}

InterpretResult run(const char* source) {
    vm.chunk = new Chunk();
    vm.stringDeduplicator = StringDeduplicator();

    Dictionary<Value, Type> globalTypes = Dictionary<Value, Type>();

    bool compileSuccess = compile(source, vm.chunk, vm.stringDeduplicator, globalTypes);

    if(!compileSuccess) {
        vm.free();
        return INTERPRET_COMPILE_ERROR;
    }

    vm.stringDeduplicator.printRefCounts();

    vm.index = 0;
    InterpretResult result = vm.run();

    vm.stringDeduplicator.printRefCounts();
    printf("Globals:\n");
    for(int i = 0; i < vm.globalValues.capacity; i++) {
        DictionaryEntry<Value, Value> entry = vm.globalValues.entries[i];
        if(entry.key.bytes == vm.globalValues.emptyKey.bytes) {
            continue;
        }

        DictionaryEntry<Value, Type>* typeEntry = globalTypes.findEntry(entry.key);
        bool success = typeEntry->key.bytes != nullptr;
        Type globalType = typeEntry->value;

        if(!success) {
            printf("Failed to get type\n");
        }

        printf("%s (%s): ", getString(entry.key), globalType.name);
        switch(getTypeTag(globalType)) {
            case TAG_BOOL: {
                printBool(entry.value);
                break;
            }
            case TAG_STRING: {
                char* string = getString(entry.value);
                printf("\"%s\"", string);
                delete[] string;
                break;
            }
            case TAG_CHAR: {
                printChar(entry.value);
                break;
            }
            case TAG_INT: {
                printInt(entry.value);
                break;
            }
            case TAG_FLOAT: {
                printFloat(entry.value);
                break;
            }
        }
        printf("\n");

        if(!success) {
            
        }
        else if(globalType == typeString) {
            vm.stringDeduplicator.removeReference(entry.value);
        }
        else if(globalType == typeAny && entry.value.bytes[0] == TAG_STRING) {
            vm.stringDeduplicator.removeReference(detagValue(entry.value));
            delete[] entry.value.bytes;
        }
        else if(!globalType.inPlace) {
            delete[] entry.value.bytes;
        }

        vm.stringDeduplicator.removeReference(entry.key);
    }

    vm.free();
    return result;
}