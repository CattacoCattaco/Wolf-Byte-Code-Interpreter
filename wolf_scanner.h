#ifndef wolf_scanner_h
#define wolf_scanner_h

#include <cstring>

#include "wolf_common.h"

typedef enum {
    // Single character tokens
    TOKEN_LEFT_PAREN, TOKEN_RIGHT_PAREN,
    TOKEN_LEFT_BRACKET, TOKEN_RIGHT_BRACKET,
    TOKEN_LEFT_BRACE, TOKEN_RIGHT_BRACE,
    TOKEN_COMMA,
    TOKEN_DOT,
    TOKEN_BIT_NOT,
    TOKEN_COLON,
    TOKEN_NEW_LINE,
    // Tokens modified by =
    TOKEN_EQUAL, TOKEN_EQUAL_EQUAL,
    TOKEN_NOT, TOKEN_NOT_EQUAL,
    TOKEN_LESS, TOKEN_LESS_EQUAL, TOKEN_LEFT_SHIFT, TOKEN_LEFT_SHIFT_EQUAL,
    TOKEN_GREATER, TOKEN_GREATER_EQUAL, TOKEN_RIGHT_SHIFT, TOKEN_RIGHT_SHIFT_EQUAL,
    TOKEN_PLUS, TOKEN_PLUS_EQUAL, TOKEN_INCREMENT,
    TOKEN_MINUS, TOKEN_MINUS_EQUAL, TOKEN_DECREMENT,
    TOKEN_STAR, TOKEN_STAR_EQUAL, TOKEN_EXPONENT, TOKEN_EXPONENT_EQUAL,
    TOKEN_SLASH, TOKEN_SLASH_EQUAL,
    TOKEN_BIT_AND, TOKEN_BIT_AND_EQUAL, TOKEN_AND, TOKEN_AND_EQUAL,
    TOKEN_BIT_OR, TOKEN_BIT_OR_EQUAL, TOKEN_OR, TOKEN_OR_EQUAL,
    TOKEN_BIT_XOR, TOKEN_BIT_XOR_EQUAL, TOKEN_XOR, TOKEN_XOR_EQUAL,
    // Long tokens
    TOKEN_IDENTIFIER, TOKEN_NUMBER, TOKEN_STRING,
    // Keywords (That aren't also symbols)
    TOKEN_TRUE, TOKEN_FALSE,
    TOKEN_NULL,
    TOKEN_IS,
    TOKEN_PRINT,
    TOKEN_RETURN,
    TOKEN_SUPER,
    TOKEN_PASS,
    TOKEN_END,
    TOKEN_BREAK, TOKEN_CONTINUE,
    TOKEN_IF, TOKEN_ELIF, TOKEN_ELSE,
    TOKEN_SWITCH,
    TOKEN_FOR, TOKEN_WHILE,
    TOKEN_CLASS, TOKEN_STRUCT,
    // Misc
    TOKEN_ERROR,
    TOKEN_EOF
} TokenType;

struct Scanner {
    const char* start;
    const char* current;
    int line;

    Scanner(const char* source) {
        start = source;
        current = source;
        line = 1;
    }

    bool isAtEnd() {
        return *current == '\0';
    }

    bool isAlpha(char c) {
        return (c >= 'A' && c <= 'Z') ||
                (c >= 'a' && c <= 'z') ||
                c == '_';
    }

    bool isDigit(char c) {
        return c >= '0' && c <= '9';
    }

    bool isWhitespace(char c) {
        return c == ' ' || c == '\t';
    }

    void removeWhitespace() {
        while(isWhitespace(peek()) || peek() == '\\') {
            if(match('\\')) {
                removeWhitespace();
                while(match('\n')) {
                    line++;
                    removeWhitespace();
                }
            }
            else {
                advance();
            }
        }

        if(peek() == '#') {
            while(peek() != '\n') {
                advance();
            }
        }
    }

    char advance() {
        current++;
        while(peek() == '\r') {
            current++;
        }
        return current[-1];
    }

    char peek() {
        return *current;
    }

    char match(char expected) {
        if(isAtEnd()) return false;
        if(*current != expected) return false;
        advance();
        return true;
    }

    TokenType checkKeyword(int checkStart, int length, const char* rest, TokenType type) {
        if(current - start == checkStart + length && memcmp(start + checkStart, rest, length) == 0) {
            return type;
        }

        return TOKEN_IDENTIFIER;
    }

    TokenType identifierType() {
        switch(start[0]) {
            case 'a': return checkKeyword(1, 2, "nd", TOKEN_AND);
            case 'b': return checkKeyword(1, 4, "reak", TOKEN_BREAK);
            case 'o': return checkKeyword(1, 1, "r", TOKEN_OR);
            case 'r': return checkKeyword(1, 5, "eturn", TOKEN_RETURN);
            case 't': return checkKeyword(1, 3, "rue", TOKEN_TRUE);
            case 'x': return checkKeyword(1, 2, "or", TOKEN_XOR);
            case 'w': return checkKeyword(1, 4, "hile", TOKEN_WHILE);
            case 'e': {
                if (current - start > 1) {
                    switch(start[1]) {
                        case 'n': return checkKeyword(2, 2, "nd", TOKEN_END);
                        case 'l': {
                            if (current - start > 2) {
                                switch(start[2]) {
                                    case 'i': return checkKeyword(3, 1, "f", TOKEN_ELIF);
                                    case 's': return checkKeyword(3, 1, "e", TOKEN_ELSE);
                                }
                            }
                            break;
                        }
                    }
                }
                break;
            }
            case 'f': {
                if (current - start > 1) {
                    switch(start[1]) {
                        case 'a': return checkKeyword(2, 3, "lse", TOKEN_FALSE);
                        case 'o': return checkKeyword(2, 1, "r", TOKEN_FOR);
                    }
                }
                break;
            }
            case 'i': {
                if (current - start == 2) {
                    switch(start[1]) {
                        case 'f': return TOKEN_IF;
                        case 's': return TOKEN_IS;
                    }
                }
                break;
            }
            case 'n': {
                if (current - start > 1) {
                    switch(start[1]) {
                        case 'o': return checkKeyword(2, 1, "t", TOKEN_NOT);
                        case 'u': return checkKeyword(2, 2, "ll", TOKEN_NULL);
                    }
                }
                break;
            }
            case 'p': {
                if (current - start > 1) {
                    switch(start[1]) {
                        case 'a': return checkKeyword(2, 2, "ss", TOKEN_PASS);
                        case 'r': return checkKeyword(2, 3, "int", TOKEN_PRINT);
                    }
                }
                break;
            }
            case 's': {
                if (current - start > 1) {
                    switch(start[1]) {
                        case 't': return checkKeyword(2, 4, "ruct", TOKEN_STRUCT);
                        case 'u': return checkKeyword(2, 3, "per", TOKEN_SUPER);
                        case 'w': return checkKeyword(2, 4, "itch", TOKEN_SWITCH);
                    }
                }
                break;
            }
        }
        return TOKEN_IDENTIFIER;
    }
};

struct Token {
    TokenType type;
    const char* start;
    int length;
    int line;

    Token() {
        type = TOKEN_EOF;
        start = NULL;
        length = 0;
        line = 0;
    }

    Token(TokenType tokenType, Scanner scanner) {
        type = tokenType;
        start = scanner.start;
        length = scanner.current - scanner.start;
        line = scanner.line;
    }
};

Scanner& getScanner();
static Token errorToken(const char* message);
Token scanToken();

#endif