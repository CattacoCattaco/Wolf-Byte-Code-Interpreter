#ifndef wolf_scanner_h
#define wolf_scanner_h

#include <cstring>

#include "wolf_common.h"
#include "wolf_string_matcher.h"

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
    TOKEN_AS,
    TOKEN_TRUE, TOKEN_FALSE,
    TOKEN_NULL,
    TOKEN_IS,
    TOKEN_CONST,
    TOKEN_PRINT,
    TOKEN_RETURN,
    TOKEN_SUPER,
    TOKEN_PASS,
    TOKEN_END,
    TOKEN_BREAK, TOKEN_CONTINUE,
    TOKEN_IF, TOKEN_ELIF, TOKEN_ELSE,
    TOKEN_SWITCH,
    TOKEN_FOR, TOKEN_WHILE,
    TOKEN_IN, TOKEN_RANGE,
    TOKEN_LAMBDA,
    TOKEN_CLASS, TOKEN_STRUCT,
    TOKEN_NEW,
    // Internal only tokens
    TOKEN_POP,
    TOKEN_VAR_DEC,
    TOKEN_VAR_GET,
    // Misc
    TOKEN_ERROR,
    TOKEN_EOF
} TokenType;

inline TokenType tokenIdentifier = TOKEN_IDENTIFIER;

struct Scanner {
    const char* start;
    const char* current;
    int line;
    StringMatcher<TokenType> identifierMatcher;

    void initializeIdentifierMatcher();

    Scanner(const char* source) {
        start = source;
        current = source;
        line = 1;
        initializeIdentifierMatcher();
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
        return c == ' ' || c == '\t' || c == '\r';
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
            while(!isAtEnd() && peek() != '\n') {
                advance();
            }
        }
    }

    char advance() {
        current++;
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
        char* match = new char[current - start + 1];
        for(int i = 0; i < current - start; i++) {
            match[i] = start[i];
        }
        match[current - start] = '\0';
        TokenType result = *identifierMatcher.checkResult(match, &tokenIdentifier);
        delete[] match;
        return result;
    }
};

struct Token {
    TokenType type;
    const char* start;
    int length;
    int line;

    Token() {
        type = TOKEN_EOF;
        start = nullptr;
        length = 0;
        line = 0;
    }

    Token(TokenType tokenType, Scanner scanner) {
        type = tokenType;
        start = scanner.start;
        length = scanner.current - scanner.start;
        line = scanner.line;
    }

    char* asString() {
        switch(type) {
            case TOKEN_LEFT_PAREN: return new char[2]{'(', '\0'};
            case TOKEN_RIGHT_PAREN: return new char[2]{')', '\0'};
            case TOKEN_LEFT_BRACKET: return new char[2]{'[', '\0'};
            case TOKEN_RIGHT_BRACKET: return new char[2]{']', '\0'};
            case TOKEN_LEFT_BRACE: return new char[2]{'{', '\0'};
            case TOKEN_RIGHT_BRACE: return new char[2]{'}', '\0'};
            case TOKEN_COMMA: return new char[2]{',', '\0'};
            case TOKEN_DOT: return new char[2]{'.', '\0'};
            case TOKEN_BIT_NOT: return new char[2]{'~', '\0'};
            case TOKEN_COLON: return new char[2]{':', '\0'};
            case TOKEN_NEW_LINE: return new char[3]{'\\', 'n', '\0'};
            case TOKEN_EQUAL: return new char[2]{'=', '\0'};
            case TOKEN_EQUAL_EQUAL: return new char[3]{'=', '=', '\0'};
            case TOKEN_NOT: return new char[4]{'n', 'o', 't', '\0'};
            case TOKEN_NOT_EQUAL: return new char[3]{'!', '=', '\0'};
            case TOKEN_LESS: return new char[2]{'<', '\0'};
            case TOKEN_LESS_EQUAL: return new char[3]{'<', '=', '\0'};
            case TOKEN_LEFT_SHIFT: return new char[3]{'<', '<', '\0'};
            case TOKEN_LEFT_SHIFT_EQUAL: return new char[4]{'<', '<', '=', '\0'};
            case TOKEN_GREATER: return new char[2]{'>', '\0'};
            case TOKEN_GREATER_EQUAL: return new char[3]{'>', '=', '\0'};
            case TOKEN_RIGHT_SHIFT: return new char[3]{'>', '>', '\0'};
            case TOKEN_RIGHT_SHIFT_EQUAL: return new char[4]{'>', '>', '=', '\0'};
            case TOKEN_PLUS: return new char[2]{'+', '\0'};
            case TOKEN_PLUS_EQUAL: return new char[3]{'+', '=', '\0'};
            case TOKEN_INCREMENT: return new char[3]{'+', '+', '\0'};
            case TOKEN_MINUS: return new char[2]{'-', '\0'};
            case TOKEN_MINUS_EQUAL: return new char[3]{'-', '=', '\0'};
            case TOKEN_DECREMENT: return new char[3]{'-', '-', '\0'};
            case TOKEN_STAR: return new char[2]{'*', '\0'};
            case TOKEN_STAR_EQUAL: return new char[3]{'*', '=', '\0'};
            case TOKEN_EXPONENT: return new char[3]{'*', '*', '\0'};
            case TOKEN_EXPONENT_EQUAL: return new char[4]{'*', '*', '=', '\0'};
            case TOKEN_SLASH: return new char[2]{'/', '\0'};
            case TOKEN_SLASH_EQUAL: return new char[3]{'/', '=', '\0'};
            case TOKEN_BIT_AND: return new char[2]{'&', '\0'};
            case TOKEN_BIT_AND_EQUAL: return new char[3]{'&', '=', '\0'};
            case TOKEN_AND: return new char[4]{'a', 'n', 'd', '\0'};
            case TOKEN_AND_EQUAL: return new char[4]{'&', '&', '=', '\0'};
            case TOKEN_BIT_OR: return new char[2]{'|', '\0'};
            case TOKEN_BIT_OR_EQUAL: return new char[3]{'|', '=', '\0'};
            case TOKEN_OR: return new char[3]{'o', 'r', '\0'};
            case TOKEN_OR_EQUAL: return new char[4]{'|', '|', '=', '\0'};
            case TOKEN_BIT_XOR: return new char[2]{'^', '\0'};
            case TOKEN_BIT_XOR_EQUAL: return new char[3]{'^', '=', '\0'};
            case TOKEN_XOR: return new char[4]{'x', 'o', 'r', '\0'};
            case TOKEN_XOR_EQUAL: return new char[4]{'^', '^', '=', '\0'};
            case TOKEN_AS: return new char[3]{'a', 's', '\0'};
            case TOKEN_TRUE: return new char[5]{'t', 'r', 'u', 'e', '\0'};
            case TOKEN_FALSE: return new char[6]{'f', 'a', 'l', 's', 'e', '\0'};
            case TOKEN_NULL: return new char[5]{'n', 'u', 'l', 'l', '\0'};
            case TOKEN_IS: return new char[3]{'i', 's', '\0'};
            case TOKEN_CONST: return new char[6]{'c', 'o', 'n', 's', 't', '\0'};
            case TOKEN_PRINT: return new char[6]{'p', 'r', 'i', 'n', 't', '\0'};
            case TOKEN_RETURN: return new char[7]{'r', 'e', 't', 'u', 'r', 'n', '\0'};
            case TOKEN_SUPER: return new char[6]{'s', 'u', 'p', 'e', 'r', '\0'};
            case TOKEN_PASS: return new char[5]{'p', 'a', 's', 's', '\0'};
            case TOKEN_END: return new char[4]{'e', 'n', 'd', '\0'};
            case TOKEN_BREAK: return new char[6]{'b', 'r', 'e', 'a', 'k', '\0'};
            case TOKEN_CONTINUE: return new char[9]{'c', 'o', 'n', 't', 'i', 'n', 'u', 'e', '\0'};
            case TOKEN_IF: return new char[3]{'i', 'f', '\0'};
            case TOKEN_ELIF: return new char[5]{'e', 'l', 'i', 'f', '\0'};
            case TOKEN_ELSE: return new char[5]{'e', 'l', 's', 'e', '\0'};
            case TOKEN_SWITCH: return new char[7]{'s', 'w', 'i', 't', 'c', 'h', '\0'};
            case TOKEN_FOR: return new char[4]{'f', 'o', 'r', '\0'};
            case TOKEN_WHILE: return new char[6]{'w', 'h', 'i', 'l', 'e', '\0'};
            case TOKEN_LAMBDA: return new char[7]{'l', 'a', 'm', 'b', 'd', 'a', '\0'};
            case TOKEN_CLASS: return new char[6]{'c', 'l', 'a', 's', 's', '\0'};
            case TOKEN_STRUCT: return new char[7]{'s', 't', 'r', 'u', 'c', 't', '\0'};
            case TOKEN_POP: return new char[4]{'p', 'o', 'p', '\0'};
            case TOKEN_VAR_DEC: return new char[8]{'v', 'a', 'r', '_', 'd', 'e', 'c', '\0'};
            case TOKEN_VAR_GET: return new char[8]{'v', 'a', 'r', '_', 'g', 'e', 't', '\0'};
            case TOKEN_ERROR: return new char[14]{'(', 'T', 'O', 'K', 'E', 'N', '_', 
                    'E', 'R', 'R', 'O', 'R', ')', '\0'};
            case TOKEN_EOF: return new char[12]{'(', 'T', 'O', 'K', 'E', 'N', '_', 
                    'E', 'O', 'F', ')', '\0'};
            case TOKEN_NUMBER: {
                if(start == nullptr) {
                    if(length == 0) {
                        return new char[2]{'0', '\0'};
                    }
                    else {
                        return new char[4]{'0', '.', '0', '\0'};
                    }
                }
                // DO NOT ADD A BREAK. THIS IS INTENTIONAL
            }
            case TOKEN_IDENTIFIER: {
                char* string = new char[length + 1];
                for(int i = 0; i < length; i++) {
                    string[i] = start[i];
                }
                string[length] = '\0';
                return string;
            }
            case TOKEN_STRING: {
                char* string = new char[length + 3];
                string[0] = '"';
                for(int i = 0; i < length; i++) {
                    string[i + 1] = start[i];
                }
                string[length + 1] = '"';
                string[length + 2] = '\0';
                return string;
            }
        }

        return new char[1]{'\0'};
    }
};

Scanner& getScanner();
static Token errorToken(const char* message);
Token scanToken();

#endif