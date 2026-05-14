#include <stdio.h>
#include <stdlib.h>

#include "wolf_common.h"
#include "wolf_chunk.h"
#include "wolf_compiler.h"
#include "wolf_scanner.h"

ASTNode* literalNode(Token valueToken) {
    return new ASTNode {
        .nodeType = AST_LITERAL,
        .token = valueToken,
        .operand1 = NULL,
        .operand2 = NULL,
    };
}

ASTNode* unaryNode(Token opToken, ASTNode* operand) {
    return new ASTNode {
        .nodeType = AST_UNARY,
        .token = opToken,
        .operand1 = operand,
        .operand2 = NULL,
    };
}

ASTNode* binaryNode(Token opToken, ASTNode* left, ASTNode* right){
    return new ASTNode {
        .nodeType = AST_BINARY,
        .token = opToken,
        .operand1 = left,
        .operand2 = right,
    };
}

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

typedef ASTNode* (*PrefixParseFn)();
typedef ASTNode* (*InfixParseFn)(ASTNode*);

struct ParseRule {
    PrefixParseFn prefix = NULL;
    InfixParseFn infix = NULL;
    Precedence precedence = PREC_NONE;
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

static void emitByte(uint8_t byte, int line) {
    currentChunk->writeByte(byte, line);
}

static void emitConstant(Value value, int line) {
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

static ASTNode* expression();
static ParseRule* getRule(TokenType tokenType);
static ASTNode* parsePrecedence(Precedence precedence);

static ASTNode* number() {
    return literalNode(parser.previous);
}

static ASTNode* grouping() {
    ASTNode* grouped = expression();
    consume(TOKEN_RIGHT_PAREN, "(Unclosed parentheses) Expected closing ')' after expression");
    return grouped;
}

static ASTNode* unaryPrefix() {
    Token opToken = parser.previous;

    ASTNode* operand = parsePrecedence(PREC_UNARY);

    return unaryNode(opToken, operand);
}

static ASTNode* binary(ASTNode* left) {
    Token opToken = parser.previous;
    ParseRule* rule = getRule(opToken.type);

    ASTNode* right = parsePrecedence((Precedence)(rule->precedence + 1));

    return binaryNode(opToken, left, right);
}

ParseRule rules[] = {
    [TOKEN_LEFT_PAREN] = {grouping, NULL, PREC_PRIMARY},
    [TOKEN_RIGHT_PAREN] = {},
    [TOKEN_LEFT_BRACKET] = {},
    [TOKEN_RIGHT_BRACKET] = {},
    [TOKEN_LEFT_BRACE] = {},
    [TOKEN_RIGHT_BRACE] = {},
    [TOKEN_COMMA] = {},
    [TOKEN_DOT] = {},
    [TOKEN_BIT_NOT] = {unaryPrefix, NULL, PREC_UNARY},
    [TOKEN_COLON] = {},
    [TOKEN_NEW_LINE] = {},
    [TOKEN_EQUAL] = {},
    [TOKEN_EQUAL_EQUAL] = {},
    [TOKEN_NOT] = {},
    [TOKEN_NOT_EQUAL] = {},
    [TOKEN_LESS] = {},
    [TOKEN_LESS_EQUAL] = {},
    [TOKEN_LEFT_SHIFT] = {NULL, binary, PREC_BITWISE},
    [TOKEN_LEFT_SHIFT_EQUAL] = {},
    [TOKEN_GREATER] = {},
    [TOKEN_GREATER_EQUAL] = {},
    [TOKEN_RIGHT_SHIFT] = {NULL, binary, PREC_BITWISE},
    [TOKEN_RIGHT_SHIFT_EQUAL] = {},
    [TOKEN_PLUS] = {unaryPrefix, binary, PREC_TERM},
    [TOKEN_PLUS_EQUAL] = {},
    [TOKEN_INCREMENT] = {},
    [TOKEN_MINUS] = {unaryPrefix, binary, PREC_TERM},
    [TOKEN_MINUS_EQUAL] = {},
    [TOKEN_DECREMENT] = {},
    [TOKEN_STAR] = {NULL, binary, PREC_FACTOR},
    [TOKEN_STAR_EQUAL] = {},
    [TOKEN_EXPONENT] = {NULL, binary, PREC_EXP},
    [TOKEN_EXPONENT_EQUAL] = {},
    [TOKEN_SLASH] = {NULL, binary, PREC_FACTOR},
    [TOKEN_SLASH_EQUAL] = {},
    [TOKEN_BIT_AND] = {NULL, binary, PREC_BITWISE},
    [TOKEN_BIT_AND_EQUAL] = {},
    [TOKEN_AND] = {},
    [TOKEN_AND_EQUAL] = {},
    [TOKEN_BIT_OR] = {NULL, binary, PREC_BITWISE},
    [TOKEN_BIT_OR_EQUAL] = {},
    [TOKEN_OR] = {},
    [TOKEN_OR_EQUAL] = {},
    [TOKEN_BIT_XOR] = {NULL, binary, PREC_BITWISE},
    [TOKEN_BIT_XOR_EQUAL] = {},
    [TOKEN_XOR] = {},
    [TOKEN_XOR_EQUAL] = {},
    [TOKEN_IDENTIFIER] = {},
    [TOKEN_NUMBER] = {number, NULL, PREC_PRIMARY},
    [TOKEN_STRING] = {},
    [TOKEN_TRUE] = {},
    [TOKEN_FALSE] = {},
    [TOKEN_NULL] = {},
    [TOKEN_IS] = {},
    [TOKEN_PRINT] = {},
    [TOKEN_RETURN] = {},
    [TOKEN_SUPER] = {},
    [TOKEN_PASS] = {},
    [TOKEN_END] = {},
    [TOKEN_BREAK] = {},
    [TOKEN_CONTINUE] = {},
    [TOKEN_IF] = {},
    [TOKEN_ELIF] = {},
    [TOKEN_ELSE] = {},
    [TOKEN_SWITCH] = {},
    [TOKEN_FOR] = {},
    [TOKEN_WHILE] = {},
    [TOKEN_CLASS] = {},
    [TOKEN_STRUCT] = {},
    [TOKEN_ERROR] = {},
    [TOKEN_EOF] = {},
};

static ParseRule* getRule(TokenType tokenType) {
    return &rules[tokenType];
}

static ASTNode* parsePrecedence(Precedence precedence) {
    advance();
    PrefixParseFn prefixRule = getRule(parser.previous.type)->prefix;
    if(prefixRule == NULL) {
        error("Expression expected");
        return NULL;
    }

    ASTNode* left = prefixRule();

    while(precedence <= getRule(parser.current.type)->precedence) {
        advance();
        InfixParseFn infixRule = getRule(parser.previous.type)->infix;
        left = infixRule(left);
    }

    return left;
}

static ASTNode* expression() {
    return parsePrecedence(PREC_ASSIGNMENT);
}

static void compileExpression(ASTNode* expression);

static void compileLiteral(ASTNode* expression) {
    emitConstant(newNumberValue(expression->token.start), expression->token.line);
}

static void compileUnary(ASTNode* expression) {
    compileExpression(expression->operand1);

    switch(expression->token.type) {
        case TOKEN_MINUS: {
            emitByte(OP_NEGATE_INT, expression->token.line);
            return;
        }
        case TOKEN_BIT_NOT: {
            emitByte(OP_NOT_INT, expression->token.line);
            return;
        }
    }
}

static void compileBinary(ASTNode* expression) {
    compileExpression(expression->operand1);
    compileExpression(expression->operand2);

    switch(expression->token.type) {
        case TOKEN_BIT_AND: {
            emitByte(OP_AND_INT, expression->token.line);
            return;
        }
        case TOKEN_BIT_OR: {
            emitByte(OP_OR_INT, expression->token.line);
            return;
        }
        case TOKEN_BIT_XOR: {
            emitByte(OP_XOR_INT, expression->token.line);
            return;
        }
        case TOKEN_LEFT_SHIFT: {
            emitByte(OP_LEFT_SHIFT_INT, expression->token.line);
            return;
        }
        case TOKEN_RIGHT_SHIFT: {
            emitByte(OP_RIGHT_SHIFT_INT, expression->token.line);
            return;
        }
        case TOKEN_PLUS: {
            emitByte(OP_ADD_INT, expression->token.line);
            return;
        }
        case TOKEN_MINUS: {
            emitByte(OP_NEGATE_INT, expression->token.line);
            emitByte(OP_ADD_INT, expression->token.line);
            return;
        }
        case TOKEN_STAR: {
            emitByte(OP_MULTIPLY_INT, expression->token.line);
            return;
        }
        case TOKEN_SLASH: {
            emitByte(OP_DIVIDE_INT, expression->token.line);
            return;
        }
        case TOKEN_EXPONENT: {
            emitByte(OP_EXPONENTIATE_INT, expression->token.line);
            return;
        }
    }
}

static void compileExpression(ASTNode* expression) {
    switch(expression->nodeType) {
        case AST_LITERAL: {
            compileLiteral(expression);
            return;
        }
        case AST_UNARY: {
            compileUnary(expression);
            return;
        }
        case AST_BINARY: {
            compileBinary(expression);
            return;
        }
    }
}

bool compile(const char* source, Chunk* chunk) {
    getScanner() = Scanner(source);

    parser = Parser();
    currentChunk = chunk;

    advance();
    ASTNode* tree = expression();
    compileExpression(tree);
    consume(TOKEN_EOF, "Expected end of expression.");
    endCompile();

    return !parser.hadError;
}