#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "wolf_common.h"
#include "wolf_dictionary.h"
#include "wolf_string_matcher.h"
#include "wolf_chunk.h"
#include "wolf_debugger.h"
#include "wolf_value.h"
#include "wolf_vm.h"

static char* readFile(const char* path) {
    FILE* file = fopen(path, "rb");
    if (file == NULL) {
        fprintf(stderr, "Could not open file \"%s\".\n", path);
        exit(74);
    }

    fseek(file, 0L, SEEK_END);
    size_t fileSize = ftell(file);
    rewind(file);

    char* buffer = new char[fileSize + 1];
    if (buffer == NULL) {
        fprintf(stderr, "Not enough memory to read \"%s\".\n", path);
        exit(74);
    }
    size_t bytesRead = fread(buffer, sizeof(char), fileSize, file);
    if (bytesRead < fileSize) {
        fprintf(stderr, "Could not read file \"%s\".\n", path);
        exit(74);
    }
    buffer[bytesRead] = '\0';

    fclose(file);
    return buffer;
}

static void runFile(const char* path) {
    char* source = readFile(path);
    InterpretResult result = run(source);
    free(source);

    if (result == INTERPRET_COMPILE_ERROR) exit(65);
    if (result == INTERPRET_RUNTIME_ERROR) exit(70);
}

int main(int argc, const char* argv[]) {
    Dictionary<Value, int64_t> strings = Dictionary<Value, int64_t>();
    strings.keyMatchFunc = stringsMatchByChars;
    strings.valueMatchFunc = [](int64_t a, int64_t b){return a == b;};
    strings.keyHashFunc = hashStringByChars;
    strings.emptyKey = newStringValue("");
    strings.emptyValue = 0;
    strings.tombstoneKey = -1;

    strings.set(newStringValue("A"), 1);
    strings.set(newStringValue("A"), 5);
    strings.set(newStringValue("B"), 1);
    
    bool success = false;
    printf("A: %d\n", strings.get(newStringValue("A"), success));
    printf("B: %d\n", strings.get(newStringValue("B"), success));

    // getVM() = VM();

    // runFile(argv[1]);

    // getVM().free();
    return 0;
}