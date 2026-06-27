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

    bool compileSuccess = compile(source, vm.chunk, vm.stringDeduplicator);

    if(!compileSuccess) {
        vm.free();
        return INTERPRET_COMPILE_ERROR;
    }

    vm.stringDeduplicator.printRefCounts();

    vm.index = 0;
    InterpretResult result = vm.run();

    vm.stringDeduplicator.printRefCounts();
    printf("Stack size: %d\n", vm.stack.size());
    printf("Globals:\n");
    while(!vm.stack.empty()) {
        size_t stack_size = vm.stack.size();

        Value value = vm.stack[stack_size - 1];
        Value identifier = vm.stack[stack_size - 2];
        uint8_t typeTag = (uint8_t) getChar(vm.stack[stack_size - 3]);

        vm.stack.pop_back();
        vm.stack.pop_back();
        vm.stack.pop_back();

        char* name = getString(identifier);
        Type type = getTagType(typeTag);

        printf("%s (%s): ", getString(identifier), type.name);
        switch(typeTag) {
            case TAG_BOOL: {
                printBool(value);
                break;
            }
            case TAG_STRING: {
                char* string = getString(value);
                printf("\"%s\"", string);
                delete[] string;
                break;
            }
            case TAG_CHAR: {
                printChar(value);
                break;
            }
            case TAG_INT: {
                printInt(value);
                break;
            }
            case TAG_FLOAT: {
                printFloat(value);
                break;
            }
        }
        printf("\n");

        if(type == typeString) {
            vm.stringDeduplicator.removeReference(value);
        }
        else if(type == typeAny && value.bytes[0] == TAG_STRING) {
            vm.stringDeduplicator.removeReference(detagValue(value));
            delete[] value.bytes;
        }
        else if(!type.inPlace) {
            delete[] value.bytes;
        }

        vm.stringDeduplicator.removeReference(identifier);
        delete[] name;
    }

    vm.free();
    return result;
}