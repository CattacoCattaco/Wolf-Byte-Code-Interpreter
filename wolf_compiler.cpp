#include <stdio.h>
#include <stdlib.h>

#include "wolf_common.h"
#include "wolf_string_matcher.h"
#include "wolf_chunk.h"
#include "wolf_compiler.h"
#include "wolf_scanner.h"

ASTNode* literalNode(Token valueToken) {
    return new ASTNode {
        .nodeType = AST_LITERAL,
        .token = valueToken,
        .operand1 = NULL,
        .operand2 = NULL,
        .returnType = typeAny,
    };
}

ASTNode* typeNode(Token identifierToken) {
    return new ASTNode {
        .nodeType = AST_TYPE,
        .token = identifierToken,
        .operand1 = NULL,
        .operand2 = NULL,
        .returnType = typeAny,
    };
}

ASTNode* typeNode(Type type, Token token) {
    return new ASTNode {
        .nodeType = AST_TYPE,
        .token = token,
        .operand1 = NULL,
        .operand2 = NULL,
        .returnType = type,
    };
}

ASTNode* unaryNode(Token opToken, ASTNode* operand) {
    return new ASTNode {
        .nodeType = AST_UNARY,
        .token = opToken,
        .operand1 = operand,
        .operand2 = NULL,
        .returnType = typeAny,
    };
}

ASTNode* binaryNode(Token opToken, ASTNode* left, ASTNode* right){
    return new ASTNode {
        .nodeType = AST_BINARY,
        .token = opToken,
        .operand1 = left,
        .operand2 = right,
        .returnType = typeAny,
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
    PREC_CONVERSION, // as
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
    StringMatcher<Type> typeStringMatcher;

    Parser() {
        hadError = false;
        panicMode = false;
        typeStringMatcher = StringMatcher<Type>();

        typeStringMatcher.addString("any", &typeAny);
        typeStringMatcher.addString("error", &typeError);
        typeStringMatcher.addString("nullable", &typeNullable);
        typeStringMatcher.addString("bool", &typeBool);
        typeStringMatcher.addString("number", &typeNumber);
        typeStringMatcher.addString("char", &typeChar);
        typeStringMatcher.addString("int", &typeInt);
        typeStringMatcher.addString("float", &typeFloat);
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

static void endCompile(Type returnType) {
    if(returnType == typeChar) {
        emitByte(OP_PRINT_CHAR, 0);
    }
    else if(returnType == typeInt) {
        emitByte(OP_PRINT_INT, 0);
    }
    else if(returnType == typeFloat) {
        emitByte(OP_PRINT_FLOAT, 0);
    }
    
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

static ASTNode* conversion(ASTNode* left) {
    Token asToken = parser.previous;
    
    consume(TOKEN_IDENTIFIER, "Expected type after as.");

    ASTNode* right = typeNode(parser.previous);

    return binaryNode(asToken, left, right);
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
    [TOKEN_AS] = {NULL, conversion, PREC_CONVERSION},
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

static Type typeCheckExpression(ASTNode* expression);

static Type typeCheckLiteral(ASTNode* expression) {
    switch(expression->token.type) {
        case TOKEN_NUMBER: {
            switch(newNumberValueAsNum(expression->token.start)[0]) {
                case NUMBER_CHAR: return typeChar;
                case NUMBER_INT: return typeInt;
                case NUMBER_FLOAT: return typeFloat;
                default: return typeError;
            }
        }
    }

    errorAt(&expression->token, "Unexpected literal expression. (Compiler malfunction!)");
    return typeError;
}

static Type typeCheckUnary(ASTNode* expression) {
    Type insideType = typeCheckExpression(expression->operand1);
    if (insideType == typeError) return typeError;

    switch(expression->token.type) {
        case TOKEN_BIT_NOT:
        case TOKEN_MINUS: {
            if(insideType.isInstanceOf(typeNumber) || insideType == typeAny) {
                return insideType;
            }
            
            char* errorMessage;
            strcpy(errorMessage, "Unexpected type: No definition of ");
            switch(expression->token.type) {
                case TOKEN_BIT_NOT: {
                    strcpy(errorMessage, "~ operator");
                    break;
                }
                case TOKEN_MINUS: {
                    strcpy(errorMessage, "- operator");
                    break;
                }
            }
            strcpy(errorMessage, " for type ");
            strcat(errorMessage, insideType.name);
            strcat(errorMessage, ".");
            errorAt(&expression->token, errorMessage);
            return typeError;
        }
    }

    errorAt(&expression->token, "Unexpected unary expression. (Compiler malfunction!)");
    return typeError;
}

static Type typeCheckBinary(ASTNode* expression) {
    Type leftType = typeCheckExpression(expression->operand1);
    Type rightType = typeCheckExpression(expression->operand2);
    
    if (leftType == typeError) return typeError;
    if (rightType == typeError) return typeError;

    switch(expression->token.type) {
        case TOKEN_BIT_AND:
        case TOKEN_BIT_OR:
        case TOKEN_BIT_XOR:
        case TOKEN_PLUS:
        case TOKEN_MINUS:
        case TOKEN_STAR:
        case TOKEN_SLASH:
        case TOKEN_EXPONENT:
        {
            if(leftType == rightType && (leftType.isInstanceOf(typeNumber) || leftType == typeAny)) {
                return leftType;
            }

            if(leftType.isInstanceOf(typeNumber) && rightType.isInstanceOf(typeNumber)) {
                if(leftType == typeNumber || rightType == typeNumber) {
                    return typeNumber;
                }
                
                Type returnType = getSurperiorNumberType(leftType, rightType);

                if(leftType != returnType) {
                    Token fakeAs = Token();
                    fakeAs.type = TOKEN_AS;
                    fakeAs.line = expression->operand1->token.line;
                    expression->operand1 = binaryNode(fakeAs, expression->operand1, 
                            typeNode(returnType, fakeAs));
                    expression->operand1->returnType = returnType;
                }
                else {
                    Token fakeAs = Token();
                    fakeAs.type = TOKEN_AS;
                    fakeAs.line = expression->operand2->token.line;
                    expression->operand2 = binaryNode(fakeAs, expression->operand2, 
                            typeNode(returnType, fakeAs));
                    expression->operand2->returnType = returnType;
                }

                return returnType;
            }

            if(leftType.couldBeInstanceOf(typeNumber) && rightType.couldBeInstanceOf(typeNumber)) {
                return typeAny;
            }

            char* errorMessage;
            strcpy(errorMessage, "Unexpected type: No definition of ");
            switch(expression->token.type) {
                case TOKEN_BIT_AND: {
                    strcpy(errorMessage, "& operator");
                    break;
                }
                case TOKEN_BIT_OR: {
                    strcpy(errorMessage, "| operator");
                    break;
                }
                case TOKEN_BIT_XOR: {
                    strcpy(errorMessage, "^ operator");
                    break;
                }
                case TOKEN_PLUS: {
                    strcpy(errorMessage, "+ operator");
                    break;
                }
                case TOKEN_MINUS: {
                    strcpy(errorMessage, "- operator");
                    break;
                }
                case TOKEN_STAR: {
                    strcpy(errorMessage, "* operator");
                    break;
                }
                case TOKEN_SLASH: {
                    strcpy(errorMessage, "/ operator");
                    break;
                }
                case TOKEN_EXPONENT: {
                    strcpy(errorMessage, "** operator");
                    break;
                }
            }
            strcpy(errorMessage, " for types ");
            strcat(errorMessage, leftType.name);
            strcpy(errorMessage, " and ");
            strcat(errorMessage, rightType.name);
            strcat(errorMessage, ".");
            errorAt(&expression->token, errorMessage);

            return typeError;
        }
        case TOKEN_LEFT_SHIFT:
        case TOKEN_RIGHT_SHIFT: {
            const char* operatorName;
            switch(expression->token.type) {
                case TOKEN_LEFT_SHIFT: {
                    operatorName = "<< operator";
                    break;
                }
                case TOKEN_RIGHT_SHIFT: {
                    operatorName = ">> operator";
                    break;
                }
            }

            if(leftType.isInstanceOf(typeNumber)) {
                if(!rightType.couldBeInstanceOf(typeNumber)) {
                    char* errorMessage;
                    strcpy(errorMessage, "Unexpected type: No definition of ");
                    strcpy(errorMessage, operatorName);
                    strcpy(errorMessage, " for types ");
                    strcat(errorMessage, leftType.name);
                    strcpy(errorMessage, " and ");
                    strcat(errorMessage, rightType.name);
                    strcat(errorMessage, ".");
                    errorAt(&expression->token, errorMessage);

                    return typeError;
                }

                if(leftType == typeFloat || leftType == typeNumber) {
                    Token fakeAs = Token();
                    fakeAs.type = TOKEN_AS;
                    fakeAs.line = expression->operand2->token.line;
                    expression->operand2 = binaryNode(fakeAs, expression->operand2, 
                            typeNode(typeChar, fakeAs));
                    expression->operand2->returnType = typeChar;

                    return leftType;
                }

                if(rightType != leftType) {
                    Token fakeAs = Token();
                    fakeAs.type = TOKEN_AS;
                    fakeAs.line = expression->operand2->token.line;
                    expression->operand2 = binaryNode(fakeAs, expression->operand2, 
                            typeNode(leftType, fakeAs));
                    expression->operand2->returnType = leftType;

                    return leftType;
                }

                return leftType;
            }

            if(leftType.couldBeInstanceOf(typeNumber)) return leftType;

            char* errorMessage;
            strcpy(errorMessage, "Unexpected type: No definition of ");
            strcpy(errorMessage, operatorName);
            strcpy(errorMessage, " for types ");
            strcat(errorMessage, leftType.name);
            strcpy(errorMessage, " and ");
            strcat(errorMessage, rightType.name);
            strcat(errorMessage, ".");
            errorAt(&expression->token, errorMessage);

            return typeError;
        }
        case TOKEN_AS: {
            return rightType;
        }
    }

    errorAt(&expression->token, "Unexpected binary expression. (Compiler malfunction!)");
    return typeError;
}

static Type typeCheckExpression(ASTNode* expression) {
    switch(expression->nodeType) {
        case AST_LITERAL: {
            expression->returnType = typeCheckLiteral(expression);
            return expression->returnType;
        }
        case AST_TYPE: {
            expression->returnType = parser.typeStringMatcher.checkResult(
                    expression->token.start, typeError);
            return expression->returnType;
        }
        case AST_UNARY: {
            expression->returnType = typeCheckUnary(expression);
            return expression->returnType;
        }
        case AST_BINARY: {
            expression->returnType = typeCheckBinary(expression);
            return expression->returnType;
        }
    }

    errorAt(&expression->token, "Unexpected expression. (Compiler malfunction!)");
    return typeError;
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

    Type returnType = expression->returnType;
    int line = expression->token.line;

    switch(expression->token.type) {
        case TOKEN_BIT_AND: {
            if(returnType == typeChar) emitByte(OP_AND_BYTE, line);
            else if(returnType == typeInt) emitByte(OP_AND_INT, line);
            else if(returnType == typeFloat) emitByte(OP_AND_FLOAT, line);
            else printf("Failed to find type for bit and!\n");
            return;
        }
        case TOKEN_BIT_OR: {
            if(returnType == typeChar) emitByte(OP_OR_BYTE, line);
            else if(returnType == typeInt) emitByte(OP_OR_INT, line);
            else if(returnType == typeFloat) emitByte(OP_OR_FLOAT, line);
            else printf("Failed to find type for bit or!\n");
            return;
        }
        case TOKEN_BIT_XOR: {
            if(returnType == typeChar) emitByte(OP_XOR_BYTE, line);
            else if(returnType == typeInt) emitByte(OP_XOR_INT, line);
            else if(returnType == typeFloat) emitByte(OP_XOR_FLOAT, line);
            else printf("Failed to find type for bit xor!\n");
            return;
        }
        case TOKEN_LEFT_SHIFT: {
            if(returnType == typeChar) emitByte(OP_LEFT_SHIFT_BYTE, line);
            else if(returnType == typeInt) emitByte(OP_LEFT_SHIFT_INT, line);
            else if(returnType == typeFloat) emitByte(OP_LEFT_SHIFT_FLOAT, line);
            else printf("Failed to find type for left shift!\n");
            return;
        }
        case TOKEN_RIGHT_SHIFT: {
            if(returnType == typeChar) emitByte(OP_RIGHT_SHIFT_BYTE, line);
            else if(returnType == typeInt) emitByte(OP_RIGHT_SHIFT_INT, line);
            else if(returnType == typeFloat) emitByte(OP_RIGHT_SHIFT_FLOAT, line);
            else printf("Failed to find type for right shift!\n");
            return;
        }
        case TOKEN_PLUS: {
            if(returnType == typeChar) emitByte(OP_ADD_CHAR, line);
            else if(returnType == typeInt) emitByte(OP_ADD_INT, line);
            else if(returnType == typeFloat) emitByte(OP_ADD_FLOAT, line);
            else printf("Failed to find type for plus!\n");
            return;
        }
        case TOKEN_MINUS: {
            if(returnType == typeChar) {
                emitByte(OP_NEGATE_CHAR, line);
                emitByte(OP_ADD_CHAR, line);
            }
            else if(returnType == typeInt) {
                emitByte(OP_NEGATE_INT, line);
                emitByte(OP_ADD_INT, line);
            }
            else if(returnType == typeFloat) {
                emitByte(OP_NEGATE_FLOAT, line);
                emitByte(OP_ADD_FLOAT, line);
            }
            else printf("Failed to find type for minus!\n");
            return;
        }
        case TOKEN_STAR: {
            printf("Multiplication of type ");
            printf(returnType.name);
            printf(".\n");
            if(returnType == typeChar) emitByte(OP_MULTIPLY_CHAR, line);
            else if(returnType == typeInt) emitByte(OP_MULTIPLY_INT, line);
            else if(returnType == typeFloat) emitByte(OP_MULTIPLY_FLOAT, line);
            else printf("Failed to find type for multiplication!\n");
            return;
        }
        case TOKEN_SLASH: {
            if(returnType == typeChar) emitByte(OP_DIVIDE_CHAR, line);
            else if(returnType == typeInt) emitByte(OP_DIVIDE_INT, line);
            else if(returnType == typeFloat) emitByte(OP_DIVIDE_FLOAT, line);
            else printf("Failed to find type for division!\n");
            return;
        }
        case TOKEN_EXPONENT: {
            if(returnType == typeChar) emitByte(OP_EXPONENTIATE_CHAR, line);
            else if(returnType == typeInt) emitByte(OP_EXPONENTIATE_INT, line);
            else if(returnType == typeFloat) emitByte(OP_EXPONENTIATE_FLOAT, line);
            else printf("Failed to find type for exponentiation!\n");
            return;
        }
        case TOKEN_AS: {
            Type startType = expression->operand1->returnType;
            int line = expression->token.line;

            if(startType == returnType) {
                return;
            }

            if(startType == typeChar) {
                if(returnType == typeInt) {
                    emitByte(OP_CHAR_TO_INT, line);
                }
                else if(returnType == typeFloat) {
                    emitByte(OP_CHAR_TO_FLOAT, line);
                }
                return;
            }
            if(startType == typeInt) {
                if(returnType == typeChar) {
                    emitByte(OP_INT_TO_CHAR, line);
                }
                else if(returnType == typeFloat) {
                    emitByte(OP_INT_TO_FLOAT, line);
                }
                return;
            }
            if(startType == typeFloat) {
                if(returnType == typeChar) {
                    emitByte(OP_FLOAT_TO_CHAR, line);
                }
                else if(returnType == typeInt) {
                    emitByte(OP_FLOAT_TO_INT, line);
                }
                return;
            }
            printf("Failed to find type for as!\n");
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
    Type returnType = typeCheckExpression(tree);
    compileExpression(tree);
    consume(TOKEN_EOF, "Expected end of expression.");
    endCompile(returnType);

    return !parser.hadError;
}