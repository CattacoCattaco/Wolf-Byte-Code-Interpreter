#include "wolf_common.h"
#include "wolf_vm.h"

VM vm;

VM& getVM() {
    return vm;
}

InterpretResult run(const char* source) {
    compile(source);
    return INTERPRET_OK;
}