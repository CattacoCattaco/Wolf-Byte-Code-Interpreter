#include <cstring>

#include "wolf_scanner.h"

Scanner scanner;

Scanner& getScanner() {
    return scanner;
}

static Token errorToken(const char* message) {
    Token token = Token(TOKEN_ERROR, scanner);
    token.start = message;
    token.length = (int)strlen(message);
}