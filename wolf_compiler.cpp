#include <stdio.h>
#include <stdlib.h>

#include "wolf_common.h"
#include "wolf_chunk.h"
#include "wolf_compiler.h"
#include "wolf_scanner.h"

typedef enum {
    PREC_NONE,
    PREC_ASSIGNMENT, // = and its variants
    PREC_BOOL, // and, or, and xor
    PREC_COMPARISON, // ==, !=, >, >=, <, <=
    PREC_BITWISE, // &, |, ^, <<, and >>
    PREC_TERM, // + and -
    PREC_FACTOR, // * and /
    PREC_EXP, // **
    PREC_UNARY, // -, !, and ~
    PREC_CALL, // . and ()
    PREC_PRIMARY, // literals and grouping
} Precedence;

typedef void (*ParseFn)();

struct ParseRule {
    ParseFn prefix;
    ParseFn infix;
    Precedence precedence;

    ParseRule(ParseFn _prefix=NULL, ParseFn _infix=NULL, Precedence _precedence=PREC_NONE) {
        prefix = _prefix;
        infix = _infix;
        precedence = _precedence;
    }
};

struct Parser {
    Token current;
    Token previous;
    bool hadError;
    bool panicMode;

    Parser() {
        hadError = false;
        panicMode = false;
    }
};

Parser parser;

Chunk* currentChunk;

static void errorAt(Token* token, const char* message) {
    if (parser.panicMode) return;

    fprintf(stderr, "[line %d] Error", token->line);

    if (token->type == TOKEN_EOF) {
        fprintf(stderr, " at end");
    } else if (token->type == TOKEN_ERROR) {
        // Nothing.
    } else {
        fprintf(stderr, " at '%.*s'", token->length, token->start);
    }

    fprintf(stderr, ": %s\n", message);
    parser.hadError = true;
    parser.panicMode = true;
}

static void error(const char* message) {
    errorAt(&parser.previous, message);
}

static void errorAtCurrent(const char* message) {
    errorAt(&parser.current, message);
}

static void advance() {
    parser.previous = parser.current;
    parser.current = scanToken();
    printf("%d\n", parser.current.type);

    if(parser.current.type == TOKEN_ERROR) {
        errorAtCurrent(parser.current.start);
    }
}

static void consume(TokenType type, const char* errorMessage) {
    if(parser.current.type != type) {
        errorAtCurrent(errorMessage);
        return;
    }

    advance();
}

static void emitReturn() {
    currentChunk->writeByte(OP_RETURN, parser.previous.line);
}

static void emitByte(uint8_t byte, int line = parser.previous.line) {
    currentChunk->writeByte(byte, line);
}

static void emitConstant(Value value, int line = parser.previous.line) {
    currentChunk->writeConstant(value, line);
}

static void endCompile() {
    emitReturn();
    #ifdef DEBUG_PRINT_CODE
        if (!parser.hadError) {
            disassembleChunk(currentChunk, "code");
        }
    #endif
}

static void expression();
static ParseRule* getRule(TokenType tokenType);
static void parsePrecedence(Precedence precedence);

static void number() {
    int value = _strtoi64(parser.previous.start, NULL, 10);
    emitConstant(value);
}

static void grouping() {
    expression();
    consume(TOKEN_RIGHT_PAREN, "(Unclosed parentheses) Expected closing ')' after expression");
}

static void unaryPrefix() {
    TokenType operatorType = parser.previous.type;
    int line = parser.previous.line;

    parsePrecedence(PREC_UNARY);

    switch(operatorType) {
        case TOKEN_MINUS:
            emitByte(OP_NEGATE, line);
            break;
        case TOKEN_BIT_NOT:
            emitByte(OP_BIT_NOT, line);
            break;
    }
}

static void binary() {
    TokenType operatorType = parser.previous.type;
    int line = parser.previous.line;
    ParseRule* rule = getRule(operatorType);

    parsePrecedence((Precedence)(rule->precedence + 1));

    switch(operatorType) {
        case TOKEN_BIT_AND:
            emitByte(OP_BIT_AND, line);
            break;
        case TOKEN_BIT_OR:
            emitByte(OP_BIT_OR, line);
            break;
        case TOKEN_BIT_XOR:
            emitByte(OP_BIT_XOR, line);
            break;
        case TOKEN_LEFT_SHIFT:
            emitByte(OP_LEFT_SHIFT, line);
            break;
        case TOKEN_RIGHT_SHIFT:
            emitByte(OP_RIGHT_SHIFT, line);
            break;
        case TOKEN_PLUS:
            emitByte(OP_ADD, line);
            break;
        case TOKEN_MINUS:
            emitByte(OP_NEGATE, line);
            emitByte(OP_ADD, line);
            break;
        case TOKEN_STAR:
            emitByte(OP_MULTIPLY, line);
            break;
        case TOKEN_SLASH:
            emitByte(OP_DIVIDE, line);
            break;
        case TOKEN_EXPONENT:
            emitByte(OP_EXPONENTIATE, line);
            break;
    }
}

ParseRule rules[] = {
    [TOKEN_LEFT_PAREN] = ParseRule(grouping, NULL, PREC_PRIMARY),
    [TOKEN_RIGHT_PAREN] = ParseRule(),
    [TOKEN_LEFT_BRACKET] = ParseRule(),
    [TOKEN_RIGHT_BRACKET] = ParseRule(),
    [TOKEN_LEFT_BRACE] = ParseRule(),
    [TOKEN_RIGHT_BRACE] = ParseRule(),
    [TOKEN_COMMA] = ParseRule(),
    [TOKEN_DOT] = ParseRule(),
    [TOKEN_BIT_NOT] = ParseRule(unaryPrefix, NULL, PREC_UNARY),
    [TOKEN_COLON] = ParseRule(),
    [TOKEN_NEW_LINE] = ParseRule(),
    [TOKEN_EQUAL] = ParseRule(),
    [TOKEN_EQUAL_EQUAL] = ParseRule(),
    [TOKEN_NOT] = ParseRule(),
    [TOKEN_NOT_EQUAL] = ParseRule(),
    [TOKEN_LESS] = ParseRule(),
    [TOKEN_LESS_EQUAL] = ParseRule(),
    [TOKEN_LEFT_SHIFT] = ParseRule(NULL, binary, PREC_BITWISE),
    [TOKEN_LEFT_SHIFT_EQUAL] = ParseRule(),
    [TOKEN_GREATER] = ParseRule(),
    [TOKEN_GREATER_EQUAL] = ParseRule(),
    [TOKEN_RIGHT_SHIFT] = ParseRule(NULL, binary, PREC_BITWISE),
    [TOKEN_RIGHT_SHIFT_EQUAL] = ParseRule(),
    [TOKEN_PLUS] = ParseRule(NULL, binary, PREC_TERM),
    [TOKEN_PLUS_EQUAL] = ParseRule(),
    [TOKEN_INCREMENT] = ParseRule(),
    [TOKEN_MINUS] = ParseRule(unaryPrefix, binary, PREC_TERM),
    [TOKEN_MINUS_EQUAL] = ParseRule(),
    [TOKEN_DECREMENT] = ParseRule(),
    [TOKEN_STAR] = ParseRule(NULL, binary, PREC_FACTOR),
    [TOKEN_STAR_EQUAL] = ParseRule(),
    [TOKEN_EXPONENT] = ParseRule(NULL, binary, PREC_FACTOR),
    [TOKEN_EXPONENT_EQUAL] = ParseRule(),
    [TOKEN_SLASH] = ParseRule(NULL, binary, PREC_FACTOR),
    [TOKEN_SLASH_EQUAL] = ParseRule(),
    [TOKEN_BIT_AND] = ParseRule(NULL, binary, PREC_BITWISE),
    [TOKEN_BIT_AND_EQUAL] = ParseRule(),
    [TOKEN_AND] = ParseRule(),
    [TOKEN_AND_EQUAL] = ParseRule(),
    [TOKEN_BIT_OR] = ParseRule(NULL, binary, PREC_BITWISE),
    [TOKEN_BIT_OR_EQUAL] = ParseRule(),
    [TOKEN_OR] = ParseRule(),
    [TOKEN_OR_EQUAL] = ParseRule(),
    [TOKEN_BIT_XOR] = ParseRule(NULL, binary, PREC_BITWISE),
    [TOKEN_BIT_XOR_EQUAL] = ParseRule(),
    [TOKEN_XOR] = ParseRule(),
    [TOKEN_XOR_EQUAL] = ParseRule(),
    [TOKEN_IDENTIFIER] = ParseRule(),
    [TOKEN_NUMBER] = ParseRule(number, NULL, PREC_PRIMARY),
    [TOKEN_STRING] = ParseRule(),
    [TOKEN_TRUE] = ParseRule(),
    [TOKEN_FALSE] = ParseRule(),
    [TOKEN_NULL] = ParseRule(),
    [TOKEN_IS] = ParseRule(),
    [TOKEN_PRINT] = ParseRule(),
    [TOKEN_RETURN] = ParseRule(),
    [TOKEN_SUPER] = ParseRule(),
    [TOKEN_PASS] = ParseRule(),
    [TOKEN_END] = ParseRule(),
    [TOKEN_BREAK] = ParseRule(),
    [TOKEN_CONTINUE] = ParseRule(),
    [TOKEN_IF] = ParseRule(),
    [TOKEN_ELIF] = ParseRule(),
    [TOKEN_ELSE] = ParseRule(),
    [TOKEN_SWITCH] = ParseRule(),
    [TOKEN_FOR] = ParseRule(),
    [TOKEN_WHILE] = ParseRule(),
    [TOKEN_CLASS] = ParseRule(),
    [TOKEN_STRUCT] = ParseRule(),
    [TOKEN_ERROR] = ParseRule(),
    [TOKEN_EOF] = ParseRule(),
};

static ParseRule* getRule(TokenType tokenType) {
    return &rules[tokenType];
}

static void parsePrecedence(Precedence precedence) {
    advance();
    ParseFn prefixRule = getRule(parser.previous.type)->prefix;
    if(prefixRule == NULL) {
        error("Expression expected");
        return;
    }

    prefixRule();

    while(precedence <= getRule(parser.current.type)->precedence) {
        advance();
        ParseFn infixRule = getRule(parser.previous.type)->infix;
        infixRule();
    }
}

static void expression() {
    parsePrecedence(PREC_ASSIGNMENT);
}

bool compile(const char* source, Chunk* chunk) {
    getScanner() = Scanner(source);

    parser = Parser();
    currentChunk = chunk;

    advance();
    expression();
    consume(TOKEN_EOF, "Expected end of expression.");
    endCompile();

    return !parser.hadError;
}