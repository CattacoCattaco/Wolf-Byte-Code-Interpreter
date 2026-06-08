#include "wolf_common.h"
#include "wolf_chunk.h"
#include "wolf_resizable_array.h"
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

    if(!compile(source, vm.chunk)) {
        vm.chunk->free();
        return INTERPRET_COMPILE_ERROR;
    }

    vm.ip = vm.chunk->code.items;
    InterpretResult result = vm.run();

    vm.chunk->free();
    delete vm.chunk;
    return result;
}