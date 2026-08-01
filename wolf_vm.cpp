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
            (String*) createString("cos", vm.stringDeduplicator).object,
            nativeCos
        ),
        NativeCallable(
            &typeFloat,
            {&typeFloat},
            (String*) createString("sin", vm.stringDeduplicator).object,
            nativeSin
        ),
        NativeCallable(
            &typeFloat,
            {&typeFloat},
            (String*) createString("tan", vm.stringDeduplicator).object,
            nativeTan
        ),
        NativeCallable(
            &typeFloat,
            {&typeFloat},
            (String*) createString("arccos", vm.stringDeduplicator).object,
            nativeArccos
        ),
        NativeCallable(
            &typeFloat,
            {&typeFloat},
            (String*) createString("arcsin", vm.stringDeduplicator).object,
            nativeArcsin
        ),
        NativeCallable(
            &typeFloat,
            {&typeFloat},
            (String*) createString("arctan", vm.stringDeduplicator).object,
            nativeArctan
        )
    };

    for(int i = 0; i < nativeCallables.size(); i++) {
        // TODO: THIS SHOULD BE MARKED
        registerObject(&nativeCallables[i]);
    }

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
        else if(type == &typeAny && ((TaggedValue*) value.object)->tagType == &typeString) {
            vm.stringDeduplicator.removeReference(detagValue(value), 1);
        }

        vm.stringDeduplicator.removeReference(identifier, 1);
        delete[] name;
    }

    vm.free();
    return result;
}

void nativeCos(VM* vm) {
    float result = cos(getFloat(vm->stack[vm->stack.size() - 1]));
    vm->stack[vm->stack.size() - 1] = Value(result);
}

void nativeSin(VM* vm) {
    float result = sin(getFloat(vm->stack[vm->stack.size() - 1]));
    vm->stack[vm->stack.size() - 1] = Value(result);
}

void nativeTan(VM* vm) {
    float result = tan(getFloat(vm->stack[vm->stack.size() - 1]));
    vm->stack[vm->stack.size() - 1] = Value(result);
}

void nativeArccos(VM* vm) {
    float result = acos(getFloat(vm->stack[vm->stack.size() - 1]));
    vm->stack[vm->stack.size() - 1] = Value(result);
}

void nativeArcsin(VM* vm) {
    float result = asin(getFloat(vm->stack[vm->stack.size() - 1]));
    vm->stack[vm->stack.size() - 1] = Value(result);
}

void nativeArctan(VM* vm) {
    float result = atan(getFloat(vm->stack[vm->stack.size() - 1]));
    vm->stack[vm->stack.size() - 1] = Value(result);
}

vector<NativeCallable> nativeCallables;