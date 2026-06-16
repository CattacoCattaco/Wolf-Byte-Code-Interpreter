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
    printf("Why is this failing?\n");
    printf("!\n");

    if(!compileSuccess) {
        vm.free();
        return INTERPRET_COMPILE_ERROR;
    }
    else {
        printf("?\n");
    }

    printf("String deduplicator's turn");

    vm.stringDeduplicator.printRefCounts();

    vm.index = 0;
    InterpretResult result = vm.run();

    vm.stringDeduplicator.printRefCounts();
    vm.free();
    return result;
}