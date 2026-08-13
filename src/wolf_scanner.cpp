#include <cstring>
#include <stdio.h>

#include "wolf_scanner.h"

Scanner scanner = Scanner("");

TokenType tokenAs = TOKEN_AS;
TokenType tokenAnd = TOKEN_AND;
TokenType tokenBreak = TOKEN_BREAK;
TokenType tokenClass = TOKEN_CLASS;
TokenType tokenContinue = TOKEN_CONTINUE;
TokenType tokenConst = TOKEN_CONST;
TokenType tokenElif = TOKEN_ELIF;
TokenType tokenElse = TOKEN_ELSE;
TokenType tokenEnd = TOKEN_END;
TokenType tokenFalse = TOKEN_FALSE;
TokenType tokenFor = TOKEN_FOR;
TokenType tokenIf = TOKEN_IF;
TokenType tokenIn = TOKEN_IN;
TokenType tokenIs = TOKEN_IS;
TokenType tokenLambda = TOKEN_LAMBDA;
TokenType tokenNew = TOKEN_NEW;
TokenType tokenNot = TOKEN_NOT;
TokenType tokenNull = TOKEN_NULL;
TokenType tokenOr = TOKEN_OR;
TokenType tokenPass = TOKEN_PASS;
TokenType tokenPrint = TOKEN_PRINT;
TokenType tokenRange = TOKEN_RANGE;
TokenType tokenReturn = TOKEN_RETURN;
TokenType tokenStruct = TOKEN_STRUCT;
TokenType tokenSuper = TOKEN_SUPER;
TokenType tokenSwitch = TOKEN_SWITCH;
TokenType tokenTrue = TOKEN_TRUE;
TokenType tokenWhile = TOKEN_WHILE;
TokenType tokenXor = TOKEN_XOR;

void Scanner::initializeIdentifierMatcher() {
    identifierMatcher = StringMatcher<TokenType>();
    identifierMatcher.addString("as", &tokenAs);
    identifierMatcher.addString("and", &tokenAnd);
    identifierMatcher.addString("break", &tokenBreak);
    identifierMatcher.addString("class", &tokenClass);
    identifierMatcher.addString("continue", &tokenContinue);
    identifierMatcher.addString("const", &tokenConst);
    identifierMatcher.addString("elif", &tokenElif);
    identifierMatcher.addString("else", &tokenElse);
    identifierMatcher.addString("end", &tokenEnd);
    identifierMatcher.addString("false", &tokenFalse);
    identifierMatcher.addString("for", &tokenFor);
    identifierMatcher.addString("if", &tokenIf);
    identifierMatcher.addString("in", &tokenIn);
    identifierMatcher.addString("is", &tokenIs);
    identifierMatcher.addString("lambda", &tokenLambda);
    identifierMatcher.addString("new", &tokenNew);
    identifierMatcher.addString("not", &tokenNot);
    identifierMatcher.addString("null", &tokenNull);
    identifierMatcher.addString("or", &tokenOr);
    identifierMatcher.addString("pass", &tokenPass);
    identifierMatcher.addString("print", &tokenPrint);
    identifierMatcher.addString("range", &tokenRange);
    identifierMatcher.addString("return", &tokenReturn);
    identifierMatcher.addString("struct", &tokenStruct);
    identifierMatcher.addString("super", &tokenSuper);
    identifierMatcher.addString("switch", &tokenSwitch);
    identifierMatcher.addString("true", &tokenTrue);
    identifierMatcher.addString("while", &tokenWhile);
    identifierMatcher.addString("xor", &tokenXor);
};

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
            scanner.line += 1;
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
            char* stringChars = new char[1];
            strcpy(stringChars, "");

            while(scanner.peek() != '"' && !scanner.isAtEnd()) {
                if(scanner.peek() == '\n') scanner.line++;

                uint32_t oldLength = strlen(stringChars);
                stringChars = (char*)reallocate(stringChars, oldLength + 1, oldLength + 2);

                if(scanner.peek() == '\\') {
                    scanner.advance();
                    switch(scanner.peek()) {
                        case '\'': {
                            strcat(stringChars, "'");
                            break;
                        }
                        case '"': {
                            strcat(stringChars, "\"");
                            break;
                        }
                        case 'n': {
                            strcat(stringChars, "\n");
                            break;
                        }
                        case 'r': {
                            strcat(stringChars, "\r");
                            break;
                        }
                        case 't': {
                            strcat(stringChars, "\t");
                            break;
                        }
                        default: {
                            strcat(stringChars, "\\");
                            continue;
                        }
                    }
                    scanner.advance();
                }
                else {
                    char* added = new char[2]{scanner.advance(), '\0'};
                    strcat(stringChars, added);
                    delete[] added;
                }
            }

            if(scanner.isAtEnd()) return errorToken("Unterminated string.");

            scanner.advance();

            Token stringToken = Token(TOKEN_STRING, scanner);
            stringToken.start = stringChars;
            stringToken.length = strlen(stringChars);
            return stringToken;
        }
    }

    char* error;
    strcpy(error, "Unexpected character '");
    strcat(error, &c);
    strcat(error, "'.");
    return errorToken(error);
}