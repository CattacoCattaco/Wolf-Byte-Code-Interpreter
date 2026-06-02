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

ASTNode* typeNode(Type type, Token fakeToken) {
    Token typeToken = Token();
    typeToken.type = TOKEN_IDENTIFIER;
    typeToken.length = strlen(type.name);
    typeToken.start = type.name;

    return new ASTNode {
        .nodeType = AST_TYPE,
        .token = typeToken,
        .operand1 = NULL,
        .operand2 = NULL,
        .operand3 = NULL,
        .returnType = type,
    };
}

ASTNode* unaryNode(Token opToken, ASTNode* operand) {
    return new ASTNode {
        .nodeType = AST_UNARY,
        .token = opToken,
        .operand1 = operand,
        .operand2 = NULL,
        .operand3 = NULL,
        .returnType = typeAny,
    };
}

ASTNode* binaryNode(Token opToken, ASTNode* left, ASTNode* right){
    return new ASTNode {
        .nodeType = AST_BINARY,
        .token = opToken,
        .operand1 = left,
        .operand2 = right,
        .operand3 = NULL,
        .returnType = typeAny,
    };
}

ASTNode* ternaryNode(Token opToken, ASTNode* cond, ASTNode* trueResult, ASTNode* falseResult){
    return new ASTNode {
        .nodeType = AST_TERNARY,
        .token = opToken,
        .operand1 = trueResult,
        .operand2 = falseResult,
        .operand3 = cond,
        .returnType = typeAny,
    };
}

typedef enum {
    PREC_NONE,
    PREC_TERNARY, // if else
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
    if(returnType == typeBool) {
        emitByte(OP_PRINT_BOOL, 0);
    }
    else if(returnType == typeString) {
        emitByte(OP_PRINT_STRING, 0);
    }
    else if(returnType == typeChar) {
        emitByte(OP_PRINT_CHAR, 0);
    }
    else if(returnType == typeInt) {
        emitByte(OP_PRINT_INT, 0);
    }
    else if(returnType == typeFloat) {
        emitByte(OP_PRINT_FLOAT, 0);
    }
    else if(returnType == typeNumber || returnType == typeAny) {
        emitByte(OP_PRINT_TAGGED, 0);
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

static ASTNode* literal() {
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

static ASTNode* ternary(ASTNode* trueResult) {
    Token ifToken = parser.previous;

    ASTNode* condition = parsePrecedence(PREC_TERNARY);

    consume(TOKEN_ELSE, "Expected else token for ternary operator");

    ASTNode* falseResult = parsePrecedence(PREC_TERNARY);

    return ternaryNode(ifToken, condition, trueResult, falseResult);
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
    [TOKEN_EQUAL_EQUAL] = {NULL, binary, PREC_COMPARISON},
    [TOKEN_NOT] = {unaryPrefix, NULL, PREC_UNARY},
    [TOKEN_NOT_EQUAL] = {NULL, binary, PREC_COMPARISON},
    [TOKEN_LESS] = {NULL, binary, PREC_COMPARISON},
    [TOKEN_LESS_EQUAL] = {NULL, binary, PREC_COMPARISON},
    [TOKEN_LEFT_SHIFT] = {NULL, binary, PREC_BITWISE},
    [TOKEN_LEFT_SHIFT_EQUAL] = {},
    [TOKEN_GREATER] = {NULL, binary, PREC_COMPARISON},
    [TOKEN_GREATER_EQUAL] = {NULL, binary, PREC_COMPARISON},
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
    [TOKEN_AND] = {NULL, binary, PREC_BOOL},
    [TOKEN_AND_EQUAL] = {},
    [TOKEN_BIT_OR] = {NULL, binary, PREC_BITWISE},
    [TOKEN_BIT_OR_EQUAL] = {},
    [TOKEN_OR] = {NULL, binary, PREC_BOOL},
    [TOKEN_OR_EQUAL] = {},
    [TOKEN_BIT_XOR] = {NULL, binary, PREC_BITWISE},
    [TOKEN_BIT_XOR_EQUAL] = {},
    [TOKEN_XOR] = {NULL, binary, PREC_BOOL},
    [TOKEN_XOR_EQUAL] = {},
    [TOKEN_IDENTIFIER] = {},
    [TOKEN_NUMBER] = {literal, NULL, PREC_PRIMARY},
    [TOKEN_STRING] = {literal, NULL, PREC_PRIMARY},
    [TOKEN_AS] = {NULL, conversion, PREC_CONVERSION},
    [TOKEN_TRUE] = {literal, NULL, PREC_PRIMARY},
    [TOKEN_FALSE] = {literal, NULL, PREC_PRIMARY},
    [TOKEN_NULL] = {},
    [TOKEN_IS] = {},
    [TOKEN_PRINT] = {},
    [TOKEN_RETURN] = {},
    [TOKEN_SUPER] = {},
    [TOKEN_PASS] = {},
    [TOKEN_END] = {},
    [TOKEN_BREAK] = {},
    [TOKEN_CONTINUE] = {},
    [TOKEN_IF] = {NULL, ternary, PREC_TERNARY},
    [TOKEN_ELIF] = {},
    [TOKEN_ELSE] = {NULL, NULL, PREC_NONE},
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
    return parsePrecedence(PREC_TERNARY);
}

static Type typeCheckExpression(ASTNode& expression);

static Type typeCheckLiteral(ASTNode& expression) {
    switch(expression.token.type) {
        case TOKEN_TRUE:
        case TOKEN_FALSE: {
            return typeBool;
        }
        case TOKEN_STRING: {
            return typeString;
        }
        case TOKEN_NUMBER: {
            Value numValue = newNumberValueAsNum(expression.token.asString());
            Type tagType = getTagType(numValue[0]);
            return tagType;
        }
    }

    errorAt(&expression.token, "Unexpected literal expression. (Compiler malfunction!)");
    return typeError;
}

static Type typeCheckUnary(ASTNode& expression) {
    Type insideType = typeCheckExpression(*expression.operand1);
    if (insideType == typeError) return typeError;

    switch(expression.token.type) {
        case TOKEN_BIT_NOT: {
            if(insideType == typeFloat) {
                errorAt(&expression.token, "Unexpected type: No definition of ~ for type float.");
                return typeError;
            }
        }
        case TOKEN_MINUS: {
            if(insideType == typeChar) {
                Token fakeAs = Token();
                fakeAs.type = TOKEN_AS;
                fakeAs.line = expression.token.line;
                expression.operand1 = binaryNode(fakeAs, expression.operand1, 
                        typeNode(typeInt, fakeAs));
                expression.operand1->returnType = typeInt;
                
                expression.returnType = typeInt;
                ASTNode* old = (ASTNode*)malloc(sizeof(expression));
                memcpy(old, &expression, sizeof(expression));
                expression = *binaryNode(fakeAs, old, 
                        typeNode(typeChar, fakeAs));
                
                return typeChar;
            }
            
            if(insideType.isInstanceOf(typeNumber) || insideType.couldBeInstanceOf(typeNumber)) {
                if(insideType == typeChar) {
                    Token fakeAs = Token();
                    fakeAs.type = TOKEN_AS;
                    fakeAs.line = expression.token.line;
                    expression.operand1 = binaryNode(fakeAs, expression.operand1, 
                            typeNode(typeInt, fakeAs));
                    expression.operand1->returnType = typeInt;

                    expression = *binaryNode(fakeAs, &expression, 
                            typeNode(typeChar, fakeAs));
                }
                return insideType;
            }
            
            char* errorMessage;
            strcpy(errorMessage, "Unexpected type: No definition of ");
            strcpy(errorMessage, expression.token.asString());
            strcpy(errorMessage, " for type ");
            strcat(errorMessage, insideType.name);
            strcat(errorMessage, ".");
            errorAt(&expression.token, errorMessage);
            return typeError;
        }
        case TOKEN_NOT: {
            if (insideType != typeBool) {
                Token fakeAs = Token();
                fakeAs.type = TOKEN_AS;
                fakeAs.line = expression.operand1->token.line;
                expression.operand1 = binaryNode(fakeAs, expression.operand1, 
                        typeNode(typeBool, fakeAs));
                expression.operand1->returnType = typeBool;
            }

            Token fakeAs = Token();
            fakeAs.type = TOKEN_AS;
            fakeAs.line = expression.token.line;
            expression.operand1 = binaryNode(fakeAs, expression.operand1, 
                    typeNode(typeBool64, fakeAs));
            expression.operand1->returnType = typeBool64;
            
            expression.returnType = typeInt;
            ASTNode* old = (ASTNode*)malloc(sizeof(expression));
            memcpy(old, &expression, sizeof(expression));
            expression = *binaryNode(fakeAs, old, 
                    typeNode(typeBool, fakeAs));
            
            return typeBool;
        }
    }

    errorAt(&expression.token, "Unexpected unary expression. (Compiler malfunction!)");
    return typeError;
}

static Type typeCheckBinary(ASTNode& expression) {
    Type leftType = typeCheckExpression(*expression.operand1);
    Type rightType = typeCheckExpression(*expression.operand2);
    
    if (leftType == typeError) return typeError;
    if (rightType == typeError) return typeError;

    switch(expression.token.type) {
        case TOKEN_PLUS: {
            if(leftType == typeString && rightType == typeString) {
                return typeString;
            }
            if(leftType == typeString) {
                if(rightType.couldBeInstanceOf(typeString)) {
                    Token fakeAs = Token();
                    fakeAs.type = TOKEN_AS;
                    fakeAs.line = expression.operand1->token.line;
                    expression.operand1 = binaryNode(fakeAs, expression.operand1, 
                            typeNode(rightType, fakeAs));
                    expression.operand1->returnType = rightType;
                    return rightType;
                }
                
                char* errorMessage;
                strcpy(errorMessage, "Unexpected type: No definition of + for types string and ");
                strcat(errorMessage, rightType.name);
                strcat(errorMessage, ".");
                errorAt(&expression.token, errorMessage);
                return typeError;
            }
            if(rightType == typeString) {
                if(leftType.couldBeInstanceOf(typeString)) {
                    Token fakeAs = Token();
                    fakeAs.type = TOKEN_AS;
                    fakeAs.line = expression.operand2->token.line;
                    expression.operand2 = binaryNode(fakeAs, expression.operand2, 
                            typeNode(leftType, fakeAs));
                    expression.operand2->returnType = leftType;
                    return leftType;
                }
                
                char* errorMessage;
                strcpy(errorMessage, "Unexpected type: No definition of + for types ");
                strcat(errorMessage, leftType.name);
                strcat(errorMessage, " and string.");
                errorAt(&expression.token, errorMessage);
                return typeError;
            }
        }
        case TOKEN_MINUS:
        case TOKEN_STAR:
        case TOKEN_SLASH:
        case TOKEN_EXPONENT: {
            if(leftType == rightType && leftType == typeChar) {
                Token fakeAs = Token();
                fakeAs.type = TOKEN_AS;
                fakeAs.line = expression.token.line;

                expression.operand1 = binaryNode(fakeAs, expression.operand1, 
                        typeNode(typeInt, fakeAs));
                expression.operand1->returnType = typeInt;

                expression.operand2 = binaryNode(fakeAs, expression.operand2, 
                        typeNode(typeInt, fakeAs));
                expression.operand2->returnType = typeInt;

                expression.returnType = typeInt;
                ASTNode* old = (ASTNode*)malloc(sizeof(expression));
                memcpy(old, &expression, sizeof(expression));
                expression = *binaryNode(fakeAs, old, 
                        typeNode(typeChar, fakeAs));
                
                return typeChar;
            }

            if(leftType == rightType && (leftType.isInstanceOf(typeNumber) || leftType == typeAny)) {
                return leftType;
            }

            if(leftType.couldBeInstanceOf(typeNumber) && rightType.couldBeInstanceOf(typeNumber)) {
                Type returnType = getSurperiorNumberType(leftType, rightType);

                if(leftType != returnType) {
                    Token fakeAs = Token();
                    fakeAs.type = TOKEN_AS;
                    fakeAs.line = expression.operand1->token.line;
                    expression.operand1 = binaryNode(fakeAs, expression.operand1, 
                            typeNode(returnType, fakeAs));
                    expression.operand1->returnType = returnType;
                }
                else {
                    Token fakeAs = Token();
                    fakeAs.type = TOKEN_AS;
                    fakeAs.line = expression.operand2->token.line;
                    expression.operand2 = binaryNode(fakeAs, expression.operand2, 
                            typeNode(returnType, fakeAs));
                    expression.operand2->returnType = returnType;
                }

                return returnType;
            }

            char* errorMessage;
            strcpy(errorMessage, "Unexpected type: No definition of ");
            strcat(errorMessage, expression.token.asString());
            strcat(errorMessage, " for types ");
            strcat(errorMessage, leftType.name);
            strcat(errorMessage, " and ");
            strcat(errorMessage, rightType.name);
            strcat(errorMessage, ".");
            errorAt(&expression.token, errorMessage);

            return typeError;
        }
        case TOKEN_BIT_AND:
        case TOKEN_BIT_OR:
        case TOKEN_BIT_XOR:
        case TOKEN_LEFT_SHIFT:
        case TOKEN_RIGHT_SHIFT: {
            if(leftType == rightType && leftType == typeChar) {
                Token fakeAs = Token();
                fakeAs.type = TOKEN_AS;
                fakeAs.line = expression.token.line;

                expression.operand1 = binaryNode(fakeAs, expression.operand1, 
                        typeNode(typeInt, fakeAs));
                expression.operand1->returnType = typeInt;

                expression.operand2 = binaryNode(fakeAs, expression.operand2, 
                        typeNode(typeInt, fakeAs));
                expression.operand2->returnType = typeInt;

                expression.returnType = typeInt;
                ASTNode* old = (ASTNode*)malloc(sizeof(expression));
                memcpy(old, &expression, sizeof(expression));
                expression = *binaryNode(fakeAs, old, 
                        typeNode(typeChar, fakeAs));
                
                return typeChar;
            }

            if(leftType == typeFloat || rightType == typeFloat) {
                char* errorMessage;
                strcpy(errorMessage, "Unexpected type: No definition of ");
                strcat(errorMessage, expression.token.asString());
                strcat(errorMessage, " for types ");
                strcat(errorMessage, leftType.name);
                strcat(errorMessage, " and ");
                strcat(errorMessage, rightType.name);
                strcat(errorMessage, ".");
                errorAt(&expression.token, errorMessage);

                return typeError;
            }

            if(leftType.couldBeInstanceOf(typeNumber) && rightType.couldBeInstanceOf(typeNumber)) {
                Type returnType = getSurperiorNumberType(leftType, rightType);

                if(leftType != returnType) {
                    Token fakeAs = Token();
                    fakeAs.type = TOKEN_AS;
                    fakeAs.line = expression.operand1->token.line;
                    expression.operand1 = binaryNode(fakeAs, expression.operand1, 
                            typeNode(returnType, fakeAs));
                    expression.operand1->returnType = returnType;
                }
                else {
                    Token fakeAs = Token();
                    fakeAs.type = TOKEN_AS;
                    fakeAs.line = expression.operand2->token.line;
                    expression.operand2 = binaryNode(fakeAs, expression.operand2, 
                            typeNode(returnType, fakeAs));
                    expression.operand2->returnType = returnType;
                }

                return returnType;
            }

            char* errorMessage;
            strcpy(errorMessage, "Unexpected type: No definition of ");
            strcat(errorMessage, expression.token.asString());
            strcat(errorMessage, " for types ");
            strcat(errorMessage, leftType.name);
            strcat(errorMessage, " and ");
            strcat(errorMessage, rightType.name);
            strcat(errorMessage, ".");
            errorAt(&expression.token, errorMessage);

            return typeError;
        }
        case TOKEN_EQUAL_EQUAL:
        case TOKEN_NOT_EQUAL: {
            if(leftType == rightType) {
                if(leftType == typeChar) {
                    Token fakeAs = Token();
                    fakeAs.type = TOKEN_AS;
                    fakeAs.line = expression.operand1->token.line;
                    expression.operand1 = binaryNode(fakeAs, expression.operand1, 
                            typeNode(typeInt, fakeAs));
                    expression.operand1->returnType = typeInt;
                    
                    fakeAs.type = TOKEN_AS;
                    fakeAs.line = expression.operand2->token.line;
                    expression.operand2 = binaryNode(fakeAs, expression.operand2, 
                            typeNode(typeInt, fakeAs));
                    expression.operand2->returnType = typeInt;
                }
                else if(leftType == typeBool) {
                    Token fakeAs = Token();
                    fakeAs.type = TOKEN_AS;
                    fakeAs.line = expression.operand1->token.line;
                    expression.operand1 = binaryNode(fakeAs, expression.operand1, 
                            typeNode(typeBool64, fakeAs));
                    expression.operand1->returnType = typeBool64;
                    
                    fakeAs.type = TOKEN_AS;
                    fakeAs.line = expression.operand2->token.line;
                    expression.operand2 = binaryNode(fakeAs, expression.operand2, 
                            typeNode(typeBool64, fakeAs));
                    expression.operand2->returnType = typeBool64;
                }

                return typeBool;
            }

            if(leftType.isInstanceOf(rightType)) {
                Token fakeAs = Token();
                fakeAs.type = TOKEN_AS;
                fakeAs.line = expression.operand1->token.line;
                expression.operand1 = binaryNode(fakeAs, expression.operand1, 
                        typeNode(rightType, fakeAs));
                expression.operand1->returnType = rightType;
                return typeBool;
            }

            if(rightType.isInstanceOf(leftType)) {
                Token fakeAs = Token();
                fakeAs.type = TOKEN_AS;
                fakeAs.line = expression.operand2->token.line;
                expression.operand2 = binaryNode(fakeAs, expression.operand2, 
                        typeNode(leftType, fakeAs));
                expression.operand2->returnType = leftType;
                return typeBool;
            }

            if(leftType.isInstanceOf(typeNumber) && rightType.isInstanceOf(typeNumber)) {
                Type surperiorType = getSurperiorNumberType(leftType, rightType);

                if(leftType != surperiorType) {
                    Token fakeAs = Token();
                    fakeAs.type = TOKEN_AS;
                    fakeAs.line = expression.operand1->token.line;
                    expression.operand1 = binaryNode(fakeAs, expression.operand1, 
                            typeNode(surperiorType, fakeAs));
                    expression.operand1->returnType = surperiorType;
                }
                else {
                    Token fakeAs = Token();
                    fakeAs.type = TOKEN_AS;
                    fakeAs.line = expression.operand2->token.line;
                    expression.operand2 = binaryNode(fakeAs, expression.operand2, 
                            typeNode(surperiorType, fakeAs));
                    expression.operand2->returnType = surperiorType;
                }

                return typeBool;
            }

            char* errorMessage;
            strcpy(errorMessage, "Unexpected type: No definition of ");
            strcat(errorMessage, expression.token.asString());
            strcat(errorMessage, " for types ");
            strcat(errorMessage, leftType.name);
            strcat(errorMessage, " and ");
            strcat(errorMessage, rightType.name);
            strcat(errorMessage, ".");
            errorAt(&expression.token, errorMessage);

            return typeError;
        }
        case TOKEN_LESS:
        case TOKEN_LESS_EQUAL:
        case TOKEN_GREATER:
        case TOKEN_GREATER_EQUAL: {
            if(!leftType.couldBeInstanceOf(typeNumber) || !rightType.couldBeInstanceOf(typeNumber)) {
                char* errorMessage;
                strcpy(errorMessage, "Unexpected type: No definition of ");
                strcat(errorMessage, expression.token.asString());
                strcat(errorMessage, " for types ");
                strcat(errorMessage, leftType.name);
                strcat(errorMessage, " and ");
                strcat(errorMessage, rightType.name);
                strcat(errorMessage, ".");
                errorAt(&expression.token, errorMessage);

                return typeError;
            }
            
            if(leftType == rightType) {
                if(leftType == typeChar) {
                    Token fakeAs = Token();
                    fakeAs.type = TOKEN_AS;
                    fakeAs.line = expression.operand1->token.line;
                    expression.operand1 = binaryNode(fakeAs, expression.operand1, 
                            typeNode(typeInt, fakeAs));
                    expression.operand1->returnType = typeInt;
                    
                    fakeAs.type = TOKEN_AS;
                    fakeAs.line = expression.operand2->token.line;
                    expression.operand2 = binaryNode(fakeAs, expression.operand2, 
                            typeNode(typeInt, fakeAs));
                    expression.operand2->returnType = typeInt;
                }
                return typeBool;
            }

            if(leftType.isInstanceOf(rightType)) {
                Token fakeAs = Token();
                fakeAs.type = TOKEN_AS;
                fakeAs.line = expression.operand1->token.line;
                expression.operand1 = binaryNode(fakeAs, expression.operand1, 
                        typeNode(rightType, fakeAs));
                expression.operand1->returnType = rightType;
                return typeBool;
            }

            if(rightType.isInstanceOf(leftType)) {
                Token fakeAs = Token();
                fakeAs.type = TOKEN_AS;
                fakeAs.line = expression.operand2->token.line;
                expression.operand2 = binaryNode(fakeAs, expression.operand2, 
                        typeNode(leftType, fakeAs));
                expression.operand2->returnType = leftType;
                return typeBool;
            }

            if(leftType.isInstanceOf(typeNumber) && rightType.isInstanceOf(typeNumber)) {
                Type surperiorType = getSurperiorNumberType(leftType, rightType);

                if(leftType != surperiorType) {
                    Token fakeAs = Token();
                    fakeAs.type = TOKEN_AS;
                    fakeAs.line = expression.operand1->token.line;
                    expression.operand1 = binaryNode(fakeAs, expression.operand1, 
                            typeNode(surperiorType, fakeAs));
                    expression.operand1->returnType = surperiorType;
                }
                else {
                    Token fakeAs = Token();
                    fakeAs.type = TOKEN_AS;
                    fakeAs.line = expression.operand2->token.line;
                    expression.operand2 = binaryNode(fakeAs, expression.operand2, 
                            typeNode(surperiorType, fakeAs));
                    expression.operand2->returnType = surperiorType;
                }

                return typeBool;
            }

            char* errorMessage;
            strcpy(errorMessage, "Unexpected type: No definition of ");
            strcat(errorMessage, expression.token.asString());
            strcat(errorMessage, " for types ");
            strcat(errorMessage, leftType.name);
            strcat(errorMessage, " and ");
            strcat(errorMessage, rightType.name);
            strcat(errorMessage, ".");
            errorAt(&expression.token, errorMessage);

            return typeError;
        }
        case TOKEN_AND:
        case TOKEN_OR:
        case TOKEN_XOR: {
            if (leftType != typeBool) {
                Token fakeAs = Token();
                fakeAs.type = TOKEN_AS;
                fakeAs.line = expression.operand1->token.line;
                expression.operand1 = binaryNode(fakeAs, expression.operand1, 
                        typeNode(typeBool, fakeAs));
                expression.operand1->returnType = typeBool;
            }
            if (rightType != typeBool) {
                Token fakeAs = Token();
                fakeAs.type = TOKEN_AS;
                fakeAs.line = expression.operand2->token.line;
                expression.operand2 = binaryNode(fakeAs, expression.operand2, 
                        typeNode(typeBool, fakeAs));
                expression.operand2->returnType = typeBool;
            }

            Token fakeAs = Token();
            fakeAs.type = TOKEN_AS;
            fakeAs.line = expression.token.line;

            expression.operand1 = binaryNode(fakeAs, expression.operand1, 
                    typeNode(typeBool64, fakeAs));
            expression.operand1->returnType = typeBool64;

            expression.operand2 = binaryNode(fakeAs, expression.operand2, 
                    typeNode(typeBool64, fakeAs));
            expression.operand2->returnType = typeBool64;

            expression.returnType = typeInt;
            ASTNode* old = (ASTNode*)malloc(sizeof(expression));
            memcpy(old, &expression, sizeof(expression));
            expression = *binaryNode(fakeAs, old, 
                    typeNode(typeBool, fakeAs));

            return typeBool;
        }
        case TOKEN_AS: {
            return rightType;
        }
    }

    errorAt(&expression.token, "Unexpected binary expression. (Compiler malfunction!)");
    return typeError;
}

static Type typeCheckTernary(ASTNode& expression) {
    Type trueResultType = typeCheckExpression(*expression.operand1);
    Type falseResultType = typeCheckExpression(*expression.operand2);
    Type conditionType = typeCheckExpression(*expression.operand3);

    if (trueResultType == typeError) return typeError;
    if (falseResultType == typeError) return typeError;
    if (conditionType == typeError) return typeError;

    if (conditionType != typeBool) {
        Token fakeAs = Token();
        fakeAs.type = TOKEN_AS;
        fakeAs.line = expression.operand3->token.line;
        expression.operand3 = binaryNode(fakeAs, expression.operand3, 
                typeNode(typeBool, fakeAs));
        expression.operand3->returnType = typeBool;
    }

    Type returnType = trueResultType;

    if (trueResultType != falseResultType) {
        returnType = trueResultType.lca(falseResultType);

        if(trueResultType != returnType) {
            Token fakeAs = Token();
            fakeAs.type = TOKEN_AS;
            fakeAs.line = expression.operand1->token.line;
            expression.operand1 = binaryNode(fakeAs, expression.operand1, 
                    typeNode(returnType, fakeAs));
            expression.operand1->returnType = returnType;
        }

        if(falseResultType != returnType) {
            Token fakeAs = Token();
            fakeAs.type = TOKEN_AS;
            fakeAs.line = expression.operand2->token.line;
            expression.operand2 = binaryNode(fakeAs, expression.operand2, 
                    typeNode(returnType, fakeAs));
            expression.operand2->returnType = returnType;
        }
    }

    expression.returnType = returnType;

    return returnType;
}

static Type typeCheckExpression(ASTNode& expression) {
    switch(expression.nodeType) {
        case AST_LITERAL: {
            expression.returnType = typeCheckLiteral(expression);
            return expression.returnType;
        }
        case AST_TYPE: {
            expression.returnType = parser.typeStringMatcher.checkResult(
                    expression.token.start, typeError);
            return expression.returnType;
        }
        case AST_UNARY: {
            expression.returnType = typeCheckUnary(expression);
            return expression.returnType;
        }
        case AST_BINARY: {
            expression.returnType = typeCheckBinary(expression);
            return expression.returnType;
        }
        case AST_TERNARY: {
            expression.returnType = typeCheckTernary(expression);
            return expression.returnType;
        }
    }

    errorAt(&expression.token, "Unexpected expression. (Compiler malfunction!)");
    return typeError;
}

static void compileExpression(ASTNode* expression);

static void compileLiteral(ASTNode* expression) {
    switch(expression->token.type) {
        case TOKEN_TRUE: {
            emitConstant(newBoolValue(true), expression->token.line);
            break;
        }
        case TOKEN_FALSE: {
            emitConstant(newBoolValue(false), expression->token.line);
            break;
        }
        case TOKEN_STRING: {
            emitConstant(newStringValue(expression->token.start), expression->token.line);
            break;
        }
        case TOKEN_NUMBER: {
            emitConstant(newNumberValue(expression->token.asString()), expression->token.line);
            break;
        }
    }
}

static void compileUnary(ASTNode* expression) {
    compileExpression(expression->operand1);

    Type inputType = expression->operand1->returnType;

    switch(expression->token.type) {
        case TOKEN_MINUS: {
            if(inputType == typeInt) emitByte(OP_NEGATE_INT, expression->token.line);
            else if(inputType == typeFloat) emitByte(OP_NEGATE_FLOAT, expression->token.line);
            else if(inputType == typeNumber || inputType == typeAny) {
                emitByte(OP_NEGATE_TAGGED, expression->token.line);
            }
            return;
        }
        case TOKEN_BIT_NOT: {
            if(inputType == typeInt) emitByte(OP_NOT_INT, expression->token.line);
            else if(inputType == typeNumber || inputType == typeAny) {
                emitByte(OP_BIT_NOT_TAGGED, expression->token.line);
            }
            return;
        }
        case TOKEN_NOT: {
            emitByte(OP_NOT_INT, expression->token.line);
            return;
        }
    }
}

static void compileBinary(ASTNode* expression) {
    compileExpression(expression->operand1);
    compileExpression(expression->operand2);

    Type returnType = expression->returnType;
    Type leftType = expression->operand1->returnType;
    int line = expression->token.line;

    switch(expression->token.type) {
        case TOKEN_BIT_AND: {
            if(returnType == typeInt) emitByte(OP_AND_INT, line);
            else if(returnType == typeNumber || returnType == typeAny) {
                emitByte(OP_AND_TAGGED, expression->token.line);
            }
            else printf("Failed to find type for bit and!\n");
            return;
        }
        case TOKEN_BIT_OR: {
            if(returnType == typeInt) emitByte(OP_OR_INT, line);
            else if(returnType == typeNumber || returnType == typeAny) {
                emitByte(OP_OR_TAGGED, expression->token.line);
            }
            else printf("Failed to find type for bit or!\n");
            return;
        }
        case TOKEN_BIT_XOR: {
            if(returnType == typeInt) emitByte(OP_XOR_INT, line);
            else if(returnType == typeNumber || returnType == typeAny) {
                emitByte(OP_XOR_TAGGED, expression->token.line);
            }
            else printf("Failed to find type for bit xor!\n");
            return;
        }
        case TOKEN_LEFT_SHIFT: {
            if(returnType == typeInt) emitByte(OP_LEFT_SHIFT_INT, line);
            else if(returnType == typeNumber || returnType == typeAny) {
                emitByte(OP_LEFT_SHIFT_TAGGED, expression->token.line);
            }
            else printf("Failed to find type for left shift!\n");
            return;
        }
        case TOKEN_RIGHT_SHIFT: {
            if(returnType == typeInt) emitByte(OP_RIGHT_SHIFT_INT, line);
            else if(returnType == typeNumber || returnType == typeAny) {
                emitByte(OP_RIGHT_SHIFT_TAGGED, expression->token.line);
            }
            else printf("Failed to find type for right shift!\n");
            return;
        }
        case TOKEN_PLUS: {
            if(returnType == typeInt) emitByte(OP_ADD_INT, line);
            else if(returnType == typeFloat) emitByte(OP_ADD_FLOAT, line);
            else if(returnType == typeString) emitByte(OP_CONCATENATE, line);
            else if(returnType == typeNumber || returnType == typeAny) {
                emitByte(OP_ADD_TAGGED, expression->token.line);
            }
            else printf("Failed to find type for plus!\n");
            return;
        }
        case TOKEN_MINUS: {
            if(returnType == typeInt) {
                emitByte(OP_NEGATE_INT, line);
                emitByte(OP_ADD_INT, line);
            }
            else if(returnType == typeFloat) {
                emitByte(OP_NEGATE_FLOAT, line);
                emitByte(OP_ADD_FLOAT, line);
            }
            else if(returnType == typeNumber || returnType == typeAny) {
                emitByte(OP_SUBTRACT_TAGGED, expression->token.line);
            }
            else printf("Failed to find type for minus!\n");
            return;
        }
        case TOKEN_STAR: {
            if(returnType == typeInt) emitByte(OP_MULTIPLY_INT, line);
            else if(returnType == typeFloat) emitByte(OP_MULTIPLY_FLOAT, line);
            else if(returnType == typeNumber || returnType == typeAny) {
                emitByte(OP_MULTIPLY_TAGGED, expression->token.line);
            }
            else printf("Failed to find type for multiplication!\n");
            return;
        }
        case TOKEN_SLASH: {
            if(returnType == typeInt) emitByte(OP_DIVIDE_INT, line);
            else if(returnType == typeFloat) emitByte(OP_DIVIDE_FLOAT, line);
            else if(returnType == typeNumber || returnType == typeAny) {
                emitByte(OP_DIVIDE_TAGGED, expression->token.line);
            }
            else printf("Failed to find type for division!\n");
            return;
        }
        case TOKEN_EXPONENT: {
            if(returnType == typeInt) emitByte(OP_EXPONENTIATE_INT, line);
            else if(returnType == typeFloat) emitByte(OP_EXPONENTIATE_FLOAT, line);
            else if(returnType == typeNumber || returnType == typeAny) {
                emitByte(OP_EXPONENTIATE_TAGGED, expression->token.line);
            }
            else printf("Failed to find type for exponentiation!\n");
            return;
        }
        case TOKEN_EQUAL_EQUAL: {
            if(leftType == typeInt || leftType == typeBool64) emitByte(OP_EQUAL_INT, line);
            else if(leftType == typeFloat) emitByte(OP_EQUAL_FLOAT, line);
            else if(leftType == typeString) emitByte(OP_EQUAL_STRING, line);
            else if(leftType == typeNumber || leftType == typeAny) emitByte(OP_EQUAL_TAGGED, line);
            else printf("Failed to find type for equality check!\n");
            return;
        }
        case TOKEN_NOT_EQUAL: {
            if(leftType == typeInt  || leftType == typeBool64) {
                emitByte(OP_EQUAL_INT, line);
                emitByte(OP_CONVERT_STATIC, line);
                emitByte(TAG_BOOL, line);
                emitByte(TAG_BOOL64, line);
                emitByte(OP_NOT_INT, line);
                emitByte(OP_CONVERT_STATIC, line);
                emitByte(TAG_INT, line);
                emitByte(TAG_BOOL, line);
            }
            else if(leftType == typeFloat) {
                emitByte(OP_EQUAL_FLOAT, line);
                emitByte(OP_CONVERT_STATIC, line);
                emitByte(TAG_BOOL, line);
                emitByte(TAG_BOOL64, line);
                emitByte(OP_NOT_INT, line);
                emitByte(OP_CONVERT_STATIC, line);
                emitByte(TAG_INT, line);
                emitByte(TAG_BOOL, line);
            }
            else if(leftType == typeString) {
                emitByte(OP_EQUAL_STRING, line);
                emitByte(OP_CONVERT_STATIC, line);
                emitByte(TAG_BOOL, line);
                emitByte(TAG_BOOL64, line);
                emitByte(OP_NOT_INT, line);
                emitByte(OP_CONVERT_STATIC, line);
                emitByte(TAG_INT, line);
                emitByte(TAG_BOOL, line);
            }
            else if(leftType == typeNumber || leftType == typeAny) {
                emitByte(OP_EQUAL_TAGGED, line);
                emitByte(OP_CONVERT_STATIC, line);
                emitByte(TAG_BOOL, line);
                emitByte(TAG_BOOL64, line);
                emitByte(OP_NOT_INT, line);
                emitByte(OP_CONVERT_STATIC, line);
                emitByte(TAG_INT, line);
                emitByte(TAG_BOOL, line);
            }
            else printf("Failed to find type for inequality check!\n");
            return;
        }
        case TOKEN_LESS: {
            if(leftType == typeInt) emitByte(OP_LESS_INT, line);
            else if(leftType == typeFloat) emitByte(OP_LESS_FLOAT, line);
            else if(leftType == typeNumber || leftType == typeAny) emitByte(OP_LESS_TAGGED, line);
            else printf("Failed to find type for less than!\n");
            return;
        }
        case TOKEN_GREATER: {
            if(leftType == typeInt) emitByte(OP_GREATER_INT, line);
            else if(leftType == typeFloat) emitByte(OP_GREATER_FLOAT, line);
            else if(leftType == typeNumber || leftType == typeAny) emitByte(OP_GREATER_TAGGED, line);
            else printf("Failed to find type for greater than!\n");
            return;
        }
        case TOKEN_LESS_EQUAL: {
            if(leftType == typeInt  || leftType == typeBool64) {
                emitByte(OP_GREATER_INT, line);
                emitByte(OP_CONVERT_STATIC, line);
                emitByte(TAG_BOOL, line);
                emitByte(TAG_BOOL64, line);
                emitByte(OP_NOT_INT, line);
                emitByte(OP_CONVERT_STATIC, line);
                emitByte(TAG_INT, line);
                emitByte(TAG_BOOL, line);
            }
            else if(leftType == typeFloat) {
                emitByte(OP_GREATER_FLOAT, line);
                emitByte(OP_CONVERT_STATIC, line);
                emitByte(TAG_BOOL, line);
                emitByte(TAG_BOOL64, line);
                emitByte(OP_NOT_INT, line);
                emitByte(OP_CONVERT_STATIC, line);
                emitByte(TAG_INT, line);
                emitByte(TAG_BOOL, line);
            }
            else if(leftType == typeNumber || leftType == typeAny) {
                emitByte(OP_GREATER_TAGGED, line);
                emitByte(OP_CONVERT_STATIC, line);
                emitByte(TAG_BOOL, line);
                emitByte(TAG_BOOL64, line);
                emitByte(OP_NOT_INT, line);
                emitByte(OP_CONVERT_STATIC, line);
                emitByte(TAG_INT, line);
                emitByte(TAG_BOOL, line);
            }
            else printf("Failed to find type for less than or equal to!\n");
            return;
        }
        case TOKEN_GREATER_EQUAL: {
            if(leftType == typeInt  || leftType == typeBool64) {
                emitByte(OP_LESS_INT, line);
                emitByte(OP_CONVERT_STATIC, line);
                emitByte(TAG_BOOL, line);
                emitByte(TAG_BOOL64, line);
                emitByte(OP_NOT_INT, line);
                emitByte(OP_CONVERT_STATIC, line);
                emitByte(TAG_INT, line);
                emitByte(TAG_BOOL, line);
            }
            else if(leftType == typeFloat) {
                emitByte(OP_LESS_FLOAT, line);
                emitByte(OP_CONVERT_STATIC, line);
                emitByte(TAG_BOOL, line);
                emitByte(TAG_BOOL64, line);
                emitByte(OP_NOT_INT, line);
                emitByte(OP_CONVERT_STATIC, line);
                emitByte(TAG_INT, line);
                emitByte(TAG_BOOL, line);
            }
            else if(leftType == typeNumber || leftType == typeAny) {
                emitByte(OP_LESS_TAGGED, line);
                emitByte(OP_CONVERT_STATIC, line);
                emitByte(TAG_BOOL, line);
                emitByte(TAG_BOOL64, line);
                emitByte(OP_NOT_INT, line);
                emitByte(OP_CONVERT_STATIC, line);
                emitByte(TAG_INT, line);
                emitByte(TAG_BOOL, line);
            }
            else printf("Failed to find type for greater than or equal to!\n");
            return;
        }
        case TOKEN_AND: {
            emitByte(OP_AND_INT, line);
            return;
        }
        case TOKEN_OR: {
            emitByte(OP_OR_INT, line);
            return;
        }
        case TOKEN_XOR: {
            emitByte(OP_XOR_INT, line);
            return;
        }
        case TOKEN_AS: {
            Type startType = expression->operand1->returnType;
            int line = expression->token.line;

            if(startType == returnType) {
                return;
            }

            if(returnType == typeAny || returnType == typeNumber) {
                if(startType == typeAny || startType == typeNumber) {
                    return;
                }

                Type tagType = startType;

                if(returnType == typeNumber && !startType.isInstanceOf(returnType)) {
                    if(startType == typeBool) {
                        emitByte(OP_CONVERT_STATIC, expression->token.line);
                        emitByte(getTypeTag(typeBool), expression->token.line);
                        emitByte(getTypeTag(typeChar), expression->token.line);
                        tagType = typeChar;
                    }
                    else {
                        char* errorMessage = (char*)malloc(29 + strlen(startType.name));
                        strcpy(errorMessage, "Cannot convert ");
                        strcat(errorMessage, startType.name);
                        strcpy(errorMessage, " to number.");

                        errorAt(&expression->token, errorMessage);
                        return;
                    }
                }
                emitByte(OP_TAG, expression->token.line);
                emitByte(getTypeTag(startType), expression->token.line);
                return;
            }
            else {
                emitByte(OP_CONVERT_STATIC, expression->token.line);
                emitByte(getTypeTag(startType), expression->token.line);
                emitByte(getTypeTag(returnType), expression->token.line);
                return;
            }
            printf("Failed to find type for as! (start type: %s, return type: %s)\n", 
                    startType.name, returnType.name);
            return;
        }
    }
}

static void compileTernary(ASTNode* expression) {
    compileExpression(expression->operand1);
    compileExpression(expression->operand2);
    compileExpression(expression->operand3);

    emitByte(OP_TERNARY, expression->token.line);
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
        case AST_TERNARY: {
            compileTernary(expression);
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
    Type returnType = typeCheckExpression(*tree);
    printf("AST: \n");
    tree->print();
    printf("\n");
    compileExpression(tree);
    consume(TOKEN_EOF, "Expected end of expression.");
    endCompile(returnType);

    return !parser.hadError;
}