#include <stdio.h>

#include "wolf_common.h"
#include "wolf_compiler.h"
#include "wolf_scanner.h"

void compile(const char* source) {
    getScanner() = Scanner(source);

    int line = -1;
    for (;;) {
        Token token = scanToken();
        if (token.line != line) {
            printf("%4d ", token.line);
            line = token.line;
        }
        else {
            printf("   | ");
        }
        printf("%2d '%.*s'\n", token.type, token.length, token.start); 

        if (token.type == TOKEN_EOF) break;
  }
}