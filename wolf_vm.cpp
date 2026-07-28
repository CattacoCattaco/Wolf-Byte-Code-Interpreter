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

    nativeCallables = {
        NativeCallable(
            &typeFloat,
            {&typeFloat},
            createString("cos", vm.stringDeduplicator).bytes,
            native_cos
        ),
        NativeCallable(
            &typeFloat,
            {&typeFloat},
            createString("sin", vm.stringDeduplicator).bytes,
            native_sin
        ),
        NativeCallable(
            &typeFloat,
            {&typeFloat},
            createString("tan", vm.stringDeduplicator).bytes,
            native_tan
        ),
        NativeCallable(
            &typeFloat,
            {&typeFloat},
            createString("arccos", vm.stringDeduplicator).bytes,
            native_arccos
        ),
        NativeCallable(
            &typeFloat,
            {&typeFloat},
            createString("arcsin", vm.stringDeduplicator).bytes,
            native_arcsin
        ),
        NativeCallable(
            &typeFloat,
            {&typeFloat},
            createString("arctan", vm.stringDeduplicator).bytes,
            native_arctan
        )
    };

    bool compileSuccess = compile(source, vm.chunk, vm.stringDeduplicator);

    if(!compileSuccess) {
        vm.free();
        return INTERPRET_COMPILE_ERROR;
    }

    vm.stringDeduplicator.printRefCounts();

    vm.funcStackOffset = 0;
    vm.index = 0;
    InterpretResult result = vm.run();

    vm.stringDeduplicator.printRefCounts();
    printf("Stack size: %d\n", vm.stack.size());
    printf("Globals:\n");
    while(!vm.stack.empty()) {
        size_t stackSize = vm.stack.size();

        Value value = vm.stack[stackSize - 1];
        Value identifier = vm.stack[stackSize - 2];
        uint8_t typeTag = vm.getCurrentVarTypeTag(stackSize);

        vm.stack.pop_back();
        vm.stack.pop_back();
        vm.stack.pop_back();

        char* name = getString(identifier);
        Type* type = getTagType(typeTag);

        printf("%s (%s): ", getString(identifier), type->name);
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

        if(type == &typeString) {
            vm.stringDeduplicator.removeReference(value, 1);
        }
        else if(type == &typeAny && value.bytes[0] == TAG_STRING) {
            vm.stringDeduplicator.removeReference(detagValue(value), 1);
            delete[] value.bytes;
        }
        else if(type->isInstanceOf(&typeCallable)) {
            
        }
        else if(!type->inPlace) {
            delete[] value.bytes;
        }

        vm.stringDeduplicator.removeReference(identifier, 1);
        delete[] name;
    }

    vm.free();
    return result;
}

void native_cos(VM* vm) {
    float result = cos(getFloat(vm->stack[vm->stack.size() - 1]));
    vm->stack[vm->stack.size() - 1] = Value(result);
}

void native_sin(VM* vm) {
    float result = sin(getFloat(vm->stack[vm->stack.size() - 1]));
    vm->stack[vm->stack.size() - 1] = Value(result);
}

void native_tan(VM* vm) {
    float result = tan(getFloat(vm->stack[vm->stack.size() - 1]));
    vm->stack[vm->stack.size() - 1] = Value(result);
}

void native_arccos(VM* vm) {
    float result = acos(getFloat(vm->stack[vm->stack.size() - 1]));
    vm->stack[vm->stack.size() - 1] = Value(result);
}

void native_arcsin(VM* vm) {
    float result = asin(getFloat(vm->stack[vm->stack.size() - 1]));
    vm->stack[vm->stack.size() - 1] = Value(result);
}

void native_arctan(VM* vm) {
    float result = atan(getFloat(vm->stack[vm->stack.size() - 1]));
    vm->stack[vm->stack.size() - 1] = Value(result);
}

vector<NativeCallable> nativeCallables;