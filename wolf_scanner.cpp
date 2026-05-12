#include <cstring>

#include "wolf_scanner.h"

Scanner scanner = Scanner("");

Scanner& getScanner() {
    return scanner;
}

static Token errorToken(const char* message) {
    Token token = Token(TOKEN_ERROR, scanner);
    token.start = message;
    token.length = (int)strlen(message);
    
    return token;
}

Token scanToken() {
    scanner.removeWhitespace();

    scanner.start = scanner.current;

    if(scanner.isAtEnd()) return Token(TOKEN_EOF, scanner);

    char c = scanner.advance();

    if(c == '\\') {
        scanner.removeWhitespace();
        while(scanner.match('\n')) {
            scanner.line++;
            scanner.removeWhitespace();
        }

        c = scanner.advance();
    }

    if(scanner.isDigit(c)) {
        while(scanner.isDigit(scanner.peek())) {
            scanner.advance();
        }

        if(scanner.peek() == '.') {
            scanner.advance();

            while(scanner.isDigit(scanner.peek())) {
                scanner.advance();
            }
        }

        return Token(TOKEN_NUMBER, scanner);
    }
    else if(scanner.isAlpha(c)) {
        while(scanner.isAlpha(scanner.peek()) || scanner.isDigit(scanner.peek())) {
            scanner.advance();
        }

        return Token(scanner.identifierType(), scanner);
    }
    
    switch (c) {
        case '(': return Token(TOKEN_LEFT_PAREN, scanner);
        case ')': return Token(TOKEN_RIGHT_PAREN, scanner);
        case '[': return Token(TOKEN_LEFT_BRACKET, scanner);
        case ']': return Token(TOKEN_RIGHT_BRACKET, scanner);
        case '{': return Token(TOKEN_LEFT_BRACE, scanner);
        case '}': return Token(TOKEN_RIGHT_BRACE, scanner);
        case ',': return Token(TOKEN_COMMA, scanner);
        case '.': return Token(TOKEN_DOT, scanner);
        case '~': return Token(TOKEN_BIT_NOT, scanner);
        case ':': return Token(TOKEN_COLON, scanner);
        case '\n': {
            scanner.line++;
            return Token(TOKEN_NEW_LINE, scanner);
        }
        case '=': {
            if(scanner.match('=')) {
                return Token(TOKEN_EQUAL_EQUAL, scanner);
            }
            else {
                return Token(TOKEN_EQUAL, scanner);
            }
        }
        case '!': {
            if(scanner.match('=')) {
                return Token(TOKEN_NOT_EQUAL, scanner);
            }
            else {
                return Token(TOKEN_NOT, scanner);
            }
        }
        case '<': {
            if(scanner.match('=')) {
                return Token(TOKEN_LESS_EQUAL, scanner);
            }
            else if(scanner.match('<')) {
                if(scanner.match('=')) {
                    return Token(TOKEN_LEFT_SHIFT_EQUAL, scanner);
                }
                else {
                    return Token(TOKEN_LEFT_SHIFT, scanner);
                }
            }
            else {
                return Token(TOKEN_LESS, scanner);
            }
        }
        case '>': {
            if(scanner.match('=')) {
                return Token(TOKEN_GREATER_EQUAL, scanner);
            }
            else if(scanner.match('>')) {
                if(scanner.match('=')) {
                    return Token(TOKEN_RIGHT_SHIFT_EQUAL, scanner);
                }
                else {
                    return Token(TOKEN_RIGHT_SHIFT, scanner);
                }
            }
            else {
                return Token(TOKEN_GREATER, scanner);
            }
        }
        case '+': {
            if(scanner.match('=')) {
                return Token(TOKEN_PLUS_EQUAL, scanner);
            }
            else if(scanner.match('+')) {
                return Token(TOKEN_INCREMENT, scanner);
            }
            else {
                return Token(TOKEN_PLUS, scanner);
            }
        }
        case '-': {
            if(scanner.match('=')) {
                return Token(TOKEN_MINUS_EQUAL, scanner);
            }
            else if(scanner.match('-')) {
                return Token(TOKEN_DECREMENT, scanner);
            }
            else {
                return Token(TOKEN_MINUS, scanner);
            }
        }
        case '*': {
            if(scanner.match('=')) {
                return Token(TOKEN_STAR_EQUAL, scanner);
            }
            else if(scanner.match('*')) {
                if(scanner.match('=')) {
                    return Token(TOKEN_EXPONENT_EQUAL, scanner);
                }
                else {
                    return Token(TOKEN_EXPONENT, scanner);
                }
            }
            else {
                return Token(TOKEN_STAR, scanner);
            }
        }
        case '/': {
            if(scanner.match('=')) {
                return Token(TOKEN_SLASH_EQUAL, scanner);
            }
            else {
                return Token(TOKEN_SLASH, scanner);
            }
        }
        case '&': {
            if(scanner.match('=')) {
                return Token(TOKEN_BIT_AND_EQUAL, scanner);
            }
            else if(scanner.match('&')) {
                if(scanner.match('=')) {
                    return Token(TOKEN_AND_EQUAL, scanner);
                }
                else {
                    return Token(TOKEN_AND, scanner);
                }
            }
            else {
                return Token(TOKEN_BIT_AND, scanner);
            }
        }
        case '|': {
            if(scanner.match('=')) {
                return Token(TOKEN_BIT_OR_EQUAL, scanner);
            }
            else if(scanner.match('|')) {
                if(scanner.match('=')) {
                    return Token(TOKEN_OR_EQUAL, scanner);
                }
                else {
                    return Token(TOKEN_OR, scanner);
                }
            }
            else {
                return Token(TOKEN_BIT_OR, scanner);
            }
        }
        case '^': {
            if(scanner.match('=')) {
                return Token(TOKEN_BIT_XOR_EQUAL, scanner);
            }
            else if(scanner.match('^')) {
                if(scanner.match('=')) {
                    return Token(TOKEN_XOR_EQUAL, scanner);
                }
                else {
                    return Token(TOKEN_XOR, scanner);
                }
            }
            else {
                return Token(TOKEN_BIT_XOR, scanner);
            }
        }
        case '"': {
            while(scanner.peek() != '"' && !scanner.isAtEnd()) {
                if(scanner.peek() == '\n') scanner.line++;
                scanner.advance();
            }

            if(scanner.isAtEnd()) return errorToken("Unterminated string.");

            scanner.advance();
            return Token(TOKEN_STRING, scanner);
        }
    }

    return errorToken("Unexpected character.");
}