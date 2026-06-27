#include <stdio.h>
#include <stdlib.h>
#include <vector>

#include "wolf_common.h"
#include "wolf_string_matcher.h"
#include "wolf_chunk.h"
#include "wolf_string_deduplicator.h"
#include "wolf_debugger.h"
#include "wolf_type_converter.h"
#include "wolf_compiler.h"
#include "wolf_scanner.h"

using std::vector;

ASTNode* literalNode(Token valueToken) {
    return new ASTNode {
        .nodeType = AST_LITERAL,
        .token = valueToken,
        .operand1 = nullptr,
        .operand2 = nullptr,
        .returnType = typeAny,
    };
}

ASTNode* identifierNode(Token identifierToken) {
    return new ASTNode {
        .nodeType = AST_IDENTIFIER,
        .token = identifierToken,
        .operand1 = nullptr,
        .operand2 = nullptr,
        .returnType = typeAny,
    };
}

ASTNode* typeNode(Token identifierToken) {
    return new ASTNode {
        .nodeType = AST_TYPE,
        .token = identifierToken,
        .operand1 = nullptr,
        .operand2 = nullptr,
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
        .operand1 = nullptr,
        .operand2 = nullptr,
        .operand3 = nullptr,
        .returnType = type,
    };
}

ASTNode* unaryNode(Token opToken, ASTNode* operand) {
    return new ASTNode {
        .nodeType = AST_UNARY,
        .token = opToken,
        .operand1 = operand,
        .operand2 = nullptr,
        .operand3 = nullptr,
        .returnType = typeAny,
    };
}

ASTNode* binaryNode(Token opToken, ASTNode* left, ASTNode* right) {
    return new ASTNode {
        .nodeType = AST_BINARY,
        .token = opToken,
        .operand1 = left,
        .operand2 = right,
        .operand3 = nullptr,
        .returnType = typeAny,
    };
}

ASTNode* ternaryNode(Token opToken, ASTNode* operand1, ASTNode* operand2, ASTNode* operand3) {
    return new ASTNode {
        .nodeType = AST_TERNARY,
        .token = opToken,
        .operand1 = operand1,
        .operand2 = operand2,
        .operand3 = operand3,
        .returnType = typeAny,
    };
}

typedef enum {
    PREC_NONE,
    PREC_ASSIGNMENT, // = and its variants
    PREC_TERNARY, // if else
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
    PrefixParseFn prefix = nullptr;
    InfixParseFn infix = nullptr;
    Precedence precedence = PREC_NONE;
};

struct Parser {
    Token future;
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
        typeStringMatcher.addString("string", &typeString);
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
    parser.current = parser.future;
    parser.future = scanToken();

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

static void escapePanicMode() {
    parser.panicMode = false;

    while(parser.current.type != TOKEN_EOF) {
        if(parser.previous.type == TOKEN_NEW_LINE) {
            return;
        }

        switch(parser.current.type) {
            case TOKEN_CLASS:
            case TOKEN_STRUCT:
            case TOKEN_IF:
            case TOKEN_ELIF:
            case TOKEN_ELSE:
            case TOKEN_SWITCH:
            case TOKEN_FOR:
            case TOKEN_WHILE:
            case TOKEN_PRINT:
            case TOKEN_RETURN: {
                return;
            }
        }

        advance();
    }
}

static Token getNonassignmentToken(Token assignmentToken) {
    switch (assignmentToken.type) {
        case TOKEN_PLUS_EQUAL: {
            assignmentToken.type = TOKEN_PLUS;
            return assignmentToken;
        }
        case TOKEN_MINUS_EQUAL: {
            assignmentToken.type = TOKEN_MINUS;
            return assignmentToken;
        }
        case TOKEN_STAR_EQUAL: {
            assignmentToken.type = TOKEN_STAR;
            return assignmentToken;
        }
        case TOKEN_SLASH_EQUAL: {
            assignmentToken.type = TOKEN_SLASH;
            return assignmentToken;
        }
        case TOKEN_EXPONENT_EQUAL: {
            assignmentToken.type = TOKEN_EXPONENT;
            return assignmentToken;
        }
        case TOKEN_LEFT_SHIFT_EQUAL: {
            assignmentToken.type = TOKEN_LEFT_SHIFT;
            return assignmentToken;
        }
        case TOKEN_RIGHT_SHIFT_EQUAL: {
            assignmentToken.type = TOKEN_RIGHT_SHIFT;
            return assignmentToken;
        }
        case TOKEN_BIT_AND_EQUAL: {
            assignmentToken.type = TOKEN_BIT_AND;
            return assignmentToken;
        }
        case TOKEN_BIT_OR_EQUAL: {
            assignmentToken.type = TOKEN_BIT_OR;
            return assignmentToken;
        }
        case TOKEN_BIT_XOR_EQUAL: {
            assignmentToken.type = TOKEN_BIT_XOR;
            return assignmentToken;
        }
        case TOKEN_AND_EQUAL: {
            assignmentToken.type = TOKEN_AND;
            return assignmentToken;
        }
        case TOKEN_OR_EQUAL: {
            assignmentToken.type = TOKEN_OR;
            return assignmentToken;
        }
        case TOKEN_XOR_EQUAL: {
            assignmentToken.type = TOKEN_XOR;
            return assignmentToken;
        }
    }

    return assignmentToken;
}

static ASTNode* expression();
static ParseRule* getRule(TokenType tokenType);
static ASTNode* parsePrecedence(Precedence precedence);

static ASTNode* literal() {
    return literalNode(parser.previous);
}

static ASTNode* identifier() {
    Token getToken = Token();
    getToken.type = TOKEN_VAR_GET;
    getToken.line = parser.previous.line;
    getToken.length = 0;

    return unaryNode(getToken, identifierNode(parser.previous));
}

static ASTNode* type(const char* errorMessage) {
    consume(TOKEN_IDENTIFIER, errorMessage);

    return typeNode(parser.previous);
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

    ASTNode* right = type("Expected type after as.");

    return binaryNode(asToken, left, right);
}

static ASTNode* assignment(ASTNode* left) {
    Token opToken = parser.previous;

    if(left->nodeType != AST_UNARY || left->operand1 == nullptr || left->token.type != TOKEN_VAR_GET 
            || left->operand1->nodeType != AST_IDENTIFIER) {
        errorAt(&left->token, "Expected identifier before assignment\n");
        return nullptr;
    }

    ASTNode* right = parsePrecedence(PREC_ASSIGNMENT);

    if(opToken.type != TOKEN_EQUAL) {
        Token nonassignmentToken = getNonassignmentToken(opToken);
        right = binaryNode(nonassignmentToken, left->duplicate(), right);
        opToken.type = TOKEN_EQUAL;
    }
    
    left->nodeType = left->operand1->nodeType;
    left->token = left->operand1->token;
    left->operand1 = left->operand1->operand1;

    return binaryNode(opToken, left, right);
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

    return ternaryNode(ifToken, trueResult, falseResult, condition);
}

ParseRule rules[] = {
    [TOKEN_LEFT_PAREN] = {grouping, nullptr, PREC_PRIMARY},
    [TOKEN_RIGHT_PAREN] = {},
    [TOKEN_LEFT_BRACKET] = {},
    [TOKEN_RIGHT_BRACKET] = {},
    [TOKEN_LEFT_BRACE] = {},
    [TOKEN_RIGHT_BRACE] = {},
    [TOKEN_COMMA] = {},
    [TOKEN_DOT] = {},
    [TOKEN_BIT_NOT] = {unaryPrefix, nullptr, PREC_UNARY},
    [TOKEN_COLON] = {},
    [TOKEN_NEW_LINE] = {},
    [TOKEN_EQUAL] = {nullptr, assignment, PREC_ASSIGNMENT},
    [TOKEN_EQUAL_EQUAL] = {nullptr, binary, PREC_COMPARISON},
    [TOKEN_NOT] = {unaryPrefix, nullptr, PREC_UNARY},
    [TOKEN_NOT_EQUAL] = {nullptr, binary, PREC_COMPARISON},
    [TOKEN_LESS] = {nullptr, binary, PREC_COMPARISON},
    [TOKEN_LESS_EQUAL] = {nullptr, binary, PREC_COMPARISON},
    [TOKEN_LEFT_SHIFT] = {nullptr, binary, PREC_BITWISE},
    [TOKEN_LEFT_SHIFT_EQUAL] = {nullptr, assignment, PREC_ASSIGNMENT},
    [TOKEN_GREATER] = {nullptr, binary, PREC_COMPARISON},
    [TOKEN_GREATER_EQUAL] = {nullptr, binary, PREC_COMPARISON},
    [TOKEN_RIGHT_SHIFT] = {nullptr, binary, PREC_BITWISE},
    [TOKEN_RIGHT_SHIFT_EQUAL] = {nullptr, assignment, PREC_ASSIGNMENT},
    [TOKEN_PLUS] = {unaryPrefix, binary, PREC_TERM},
    [TOKEN_PLUS_EQUAL] = {nullptr, assignment, PREC_ASSIGNMENT},
    [TOKEN_INCREMENT] = {},
    [TOKEN_MINUS] = {unaryPrefix, binary, PREC_TERM},
    [TOKEN_MINUS_EQUAL] = {nullptr, assignment, PREC_ASSIGNMENT},
    [TOKEN_DECREMENT] = {},
    [TOKEN_STAR] = {nullptr, binary, PREC_FACTOR},
    [TOKEN_STAR_EQUAL] = {nullptr, assignment, PREC_ASSIGNMENT},
    [TOKEN_EXPONENT] = {nullptr, binary, PREC_EXP},
    [TOKEN_EXPONENT_EQUAL] = {nullptr, assignment, PREC_ASSIGNMENT},
    [TOKEN_SLASH] = {nullptr, binary, PREC_FACTOR},
    [TOKEN_SLASH_EQUAL] = {nullptr, assignment, PREC_ASSIGNMENT},
    [TOKEN_BIT_AND] = {nullptr, binary, PREC_BITWISE},
    [TOKEN_BIT_AND_EQUAL] = {nullptr, assignment, PREC_ASSIGNMENT},
    [TOKEN_AND] = {nullptr, binary, PREC_BOOL},
    [TOKEN_AND_EQUAL] = {nullptr, assignment, PREC_ASSIGNMENT},
    [TOKEN_BIT_OR] = {nullptr, binary, PREC_BITWISE},
    [TOKEN_BIT_OR_EQUAL] = {nullptr, assignment, PREC_ASSIGNMENT},
    [TOKEN_OR] = {nullptr, binary, PREC_BOOL},
    [TOKEN_OR_EQUAL] = {nullptr, assignment, PREC_ASSIGNMENT},
    [TOKEN_BIT_XOR] = {nullptr, binary, PREC_BITWISE},
    [TOKEN_BIT_XOR_EQUAL] = {nullptr, assignment, PREC_ASSIGNMENT},
    [TOKEN_XOR] = {nullptr, binary, PREC_BOOL},
    [TOKEN_XOR_EQUAL] = {nullptr, assignment, PREC_ASSIGNMENT},
    [TOKEN_IDENTIFIER] = {identifier, nullptr, PREC_PRIMARY},
    [TOKEN_NUMBER] = {literal, nullptr, PREC_PRIMARY},
    [TOKEN_STRING] = {literal, nullptr, PREC_PRIMARY},
    [TOKEN_AS] = {nullptr, conversion, PREC_CONVERSION},
    [TOKEN_TRUE] = {literal, nullptr, PREC_PRIMARY},
    [TOKEN_FALSE] = {literal, nullptr, PREC_PRIMARY},
    [TOKEN_NULL] = {},
    [TOKEN_IS] = {},
    [TOKEN_PRINT] = {},
    [TOKEN_RETURN] = {},
    [TOKEN_SUPER] = {},
    [TOKEN_PASS] = {},
    [TOKEN_END] = {},
    [TOKEN_BREAK] = {},
    [TOKEN_CONTINUE] = {},
    [TOKEN_IF] = {nullptr, ternary, PREC_TERNARY},
    [TOKEN_ELIF] = {},
    [TOKEN_ELSE] = {nullptr, nullptr, PREC_NONE},
    [TOKEN_SWITCH] = {},
    [TOKEN_FOR] = {},
    [TOKEN_WHILE] = {},
    [TOKEN_CLASS] = {},
    [TOKEN_STRUCT] = {},
    [TOKEN_POP] = {},
    [TOKEN_VAR_DEC] = {},
    [TOKEN_VAR_GET] = {},
    [TOKEN_ERROR] = {},
    [TOKEN_EOF] = {},
};

static ParseRule* getRule(TokenType tokenType) {
    return &rules[tokenType];
}

static ASTNode* parsePrecedence(Precedence precedence) {
    advance();
    PrefixParseFn prefixRule = getRule(parser.previous.type)->prefix;
    if(prefixRule == nullptr) {
        error("Expression expected");
        return nullptr;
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

static ASTNode* statement() {
    if(parser.current.type == TOKEN_PRINT) {
        Token printToken = parser.current;
        advance();
        consume(TOKEN_LEFT_PAREN, "Expected token '(' after print instruction");
        ASTNode* printStatement = unaryNode(printToken, expression());
        consume(TOKEN_RIGHT_PAREN, "Expected token ')' after print instruction");
        return printStatement;
    }
    else {
        Token popToken = Token();
        popToken.start = parser.current.start;
        popToken.length = 0;
        popToken.line = parser.current.line;
        popToken.type = TOKEN_POP;
        ASTNode* expressionStatement = unaryNode(popToken, expression());
        return expressionStatement;
    }

    return nullptr;
}

static Type typeCheckType(ASTNode& expression);

static ASTNode* varOrFuncDeclaration(StringDeduplicator& stringDeduplicator) {
    Token decToken = Token();
    decToken.type = TOKEN_VAR_DEC;
    decToken.length = 0;
    decToken.start = parser.current.start;
    decToken.line = parser.current.line;
 
    ASTNode* typeNode = type("Expected type in declaration");

    consume(TOKEN_IDENTIFIER, "Expected variable or function name");
    Token name = parser.previous;
    createString(name.asString(), stringDeduplicator);
    ASTNode* nameNode = identifierNode(name);

    ASTNode* initializerNode;

    if(parser.current.type != TOKEN_EQUAL) {
        Token literalToken = Token();
        literalToken.line = name.line;
        literalToken.length = 0;
        literalToken.start = nullptr;

        switch(getTypeTag(typeCheckType(*typeNode))) {
            case TAG_NULLABLE:
            case TAG_ANY: {
                literalToken.type = TOKEN_NULL;
                break;
            }
            case TAG_BOOL: {
                literalToken.type = TOKEN_FALSE;
                break;
            }
            case TAG_STRING: {
                literalToken.type = TOKEN_STRING;
                literalToken.start = new char[1]{'\0'};
            }
            case TAG_CHAR:
            case TAG_INT:
            case TAG_NUMBER: {
                literalToken.type = TOKEN_NUMBER;
                break;
            }
            case TAG_FLOAT: {
                literalToken.type = TOKEN_NUMBER;
                literalToken.length = 1;
                break;
            }
        }

        initializerNode = literalNode(literalToken);
    }
    else {
        advance();

        initializerNode = expression();
    }
    
    return ternaryNode(decToken, typeNode, nameNode, initializerNode);
}

static ASTNode* declaration(StringDeduplicator& stringDeduplicator) {
    if(parser.current.type == TOKEN_IDENTIFIER) {
        if(parser.future.type == TOKEN_IDENTIFIER) {
            return varOrFuncDeclaration(stringDeduplicator);
        }
        else {
            return statement();
        }
    }
    else {
        return statement();
    }
}

static vector<ASTNode*> getStatements(StringDeduplicator& stringDeduplicator) {
    vector<ASTNode*> globalVarDecs = {};
    vector<ASTNode*> statements = {};

    while(parser.current.type != TOKEN_EOF) {
        while(parser.current.type == TOKEN_NEW_LINE) {
            advance();
        }
        
        ASTNode* nextStatement = declaration(stringDeduplicator);
        if(nextStatement->token.type == TOKEN_VAR_DEC) {
            globalVarDecs.push_back(nextStatement);
        }
        else {
            statements.push_back(nextStatement);
        }

        if(parser.panicMode) {
            escapePanicMode();
        }

        if(parser.current.type == TOKEN_EOF) {
            break;
        }
        else {
            consume(TOKEN_NEW_LINE, "Expected new line after statement.");
        }
    }

    size_t globalVarCount = globalVarDecs.size();
    size_t statementsCount = statements.size();

    printf("There are %d global var dec statements\n", globalVarDecs.size());
    printf("There are %d other statements\n", statements.size());

    vector<ASTNode*> allStatements = {};

    for(int i = 0; i < globalVarCount; i++) {
        allStatements.push_back(globalVarDecs[i]);
    }
    for(int i = 0; i < statementsCount; i++) {
        allStatements.push_back(statements[i]);
    }

    while(!globalVarDecs.empty()) {
        globalVarDecs.pop_back();
    }
    while(!statements.empty()) {
        statements.pop_back();
    }

    printf("There are %d total statements\n", allStatements.size());

    return allStatements;
}

static Type typeCheckStatement(ASTNode& expression, StringDeduplicator& stringDeduplicator,
        vector<VarType>& globalTypes);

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
            if(expression.token.start == nullptr) {
                return expression.token.length == 0 ? typeInt : typeFloat;
            }

            char* string = expression.token.asString();
            Value numValue = newNumberValueAsNum(string);
            delete[] string;
            Type tagType = getTagType(numValue.bytes[0]);
            return tagType;
        }
    }

    errorAt(&expression.token, "Unexpected literal expression. (Compiler malfunction!)");
    return typeError;
}

static Type typeCheckIdentifier(ASTNode& expression, StringDeduplicator& stringDeduplicator,
        vector<VarType>& globalTypes) {
    Value identifierName = getString(expression.token.asString(), stringDeduplicator);

    Type type = typeVoid;

    for(int i = globalTypes.size() - 1; i >= 0; i--) {
        if(globalTypes[i].nameString.bytes == identifierName.bytes) {
            type = globalTypes[i].type;
            printf("Found type: %s\n", type.name);
            break;
        }
    }

    if(type == typeVoid) {
        char* errorMessage;
        strcpy(errorMessage, "Identifier '");
        strcat(errorMessage, getString(identifierName));
        strcat(errorMessage, "' does not exist.");
        errorAt(&expression.token, errorMessage);

        delete[] errorMessage;

        return typeError;
    }

    if(type == typeError) {
        errorAt(&expression.token, "Error finding identifier type.");
    }

    return type;
}

static Type typeCheckType(ASTNode& expression) {
    Type type = parser.typeStringMatcher.checkResult(expression.token.asString(), typeError);
    
    if(type == typeError) {
        char* errorMessage;
        strcpy(errorMessage, "Type '");
        strcat(errorMessage, expression.token.asString());
        strcat(errorMessage, "' not recognized.");
        errorAt(&expression.token, errorMessage);

        delete[] errorMessage;
    }

    return type;
}

static Type typeCheckUnary(ASTNode& expression, StringDeduplicator& stringDeduplicator,
        vector<VarType>& globalTypes) {
    Type insideType = typeCheckStatement(*expression.operand1, stringDeduplicator,
            globalTypes);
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
                ASTNode* old = new ASTNode;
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
            expression.returnType = typeInt;
            ASTNode* old = new ASTNode;
            memcpy(old, &expression, sizeof(expression));
            expression = *binaryNode(fakeAs, old, 
                    typeNode(typeBool, fakeAs));
            
            return typeBool;
        }
        case TOKEN_PRINT: {
            if (insideType != typeString) {
                Token fakeAs = Token();
                fakeAs.type = TOKEN_AS;
                fakeAs.line = expression.operand1->token.line;
                expression.operand1 = binaryNode(fakeAs, expression.operand1, 
                        typeNode(typeString, fakeAs));
                expression.operand1->returnType = typeString;
            }

            return typeVoid;
        }
        case TOKEN_POP: {
            return typeVoid;
        }
        case TOKEN_VAR_GET: {
            return insideType;
        }
    }

    errorAt(&expression.token, "Unexpected unary expression. (Compiler malfunction!)");
    return typeError;
}

static Type typeCheckBinary(ASTNode& expression, StringDeduplicator& stringDeduplicator,
        vector<VarType>& globalTypes) {
    Type leftType = typeCheckStatement(*expression.operand1, stringDeduplicator,
            globalTypes);
    Type rightType = typeCheckStatement(*expression.operand2, stringDeduplicator,
            globalTypes);
    
    if (leftType == typeError) return typeError;
    if (rightType == typeError) return typeError;

    printf("Entering switch\n");
    printf("Expression type: %d\n", expression.nodeType);
    printf("Left expression type: %d\n", expression.operand1->nodeType);
    printf("Right expression type: %d\n", expression.operand2->nodeType);
    printf("Token: %d\n", expression.token.type);
    printf("Left return type: %s\n", leftType.name);
    printf("Right return type: %s\n", rightType.name);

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
                ASTNode* old = new ASTNode;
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
            bool isShift = expression.token.type == TOKEN_LEFT_SHIFT || 
                    expression.token.type == TOKEN_RIGHT_SHIFT;
            
            if(leftType == rightType && leftType == typeChar) {
                if(isShift) {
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
                    ASTNode* old = new ASTNode;
                    memcpy(old, &expression, sizeof(expression));
                    expression = *binaryNode(fakeAs, old, 
                        typeNode(typeChar, fakeAs));
                }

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

            return typeBool;
        }
        case TOKEN_AS: {
            if(!canConvertExplicit(getTypeTag(leftType), getTypeTag(rightType))) {
                char* errorMessage;
                strcpy(errorMessage, "Cannot convert ");
                strcat(errorMessage, leftType.name);
                strcpy(errorMessage, " to ");
                strcat(errorMessage, rightType.name);
                strcpy(errorMessage, ".");

                errorAt(&expression.token, errorMessage);
                delete[] errorMessage;
                return typeError;
            }

            return rightType;
        }
        case TOKEN_EQUAL: {
            printf("Left type: %d, Right type: %d\n", expression.operand1->nodeType, expression.operand2->nodeType);
            uint8_t leftTag = getTypeTag(leftType);
            uint8_t rightTag = getTypeTag(rightType);

            if(canConvertImplicit(rightTag, leftTag)) {
                if(rightTag != leftTag) {
                    Token fakeAs = Token();
                    fakeAs.type = TOKEN_AS;
                    fakeAs.line = expression.operand2->token.line;
                    expression.operand2 = binaryNode(fakeAs, expression.operand2, 
                            typeNode(leftType, fakeAs));
                    expression.operand2->returnType = leftType;
                }

                return leftType;
            }
            else {
                char* errorMessage;
                strcpy(errorMessage, "Cannot implicitly convert value of type ");
                strcat(errorMessage, rightType.name);
                strcat(errorMessage, " to type ");
                strcat(errorMessage, leftType.name);
                strcat(errorMessage, ".");
                errorAt(&expression.token, errorMessage);

                return typeError;
            }
        }
    }

    errorAt(&expression.token, "Unexpected binary expression. (Compiler malfunction!)");
    return typeError;
}

static Type typeCheckTernary(ASTNode& expression, StringDeduplicator& stringDeduplicator,
        vector<VarType>& globalTypes) {
    Type firstType = typeCheckStatement(*expression.operand1, stringDeduplicator,
            globalTypes);
    
    if(expression.token.type == TOKEN_VAR_DEC) {
        printf("Var type: %s\n", firstType.name);
        char* originalName = expression.operand2->token.asString();
        printf("Original Name: %s\n", originalName);
        Value nameString = getString(originalName, stringDeduplicator);

        VarType varTypeEntry = {
            .nameString = nameString,
            .type = firstType,
        };

        printf("Var type: %s\n", varTypeEntry.type.name);
        printf("Var name: %s\n", getString(nameString));

        globalTypes.push_back(varTypeEntry);
    }

    Type secondType = typeCheckStatement(*expression.operand2, stringDeduplicator,
            globalTypes);
    Type thirdType = typeCheckStatement(*expression.operand3, stringDeduplicator,
            globalTypes);

    if (firstType == typeError) return typeError;
    if (secondType == typeError) return typeError;
    if (thirdType == typeError) return typeError;

    switch(expression.token.type) {
        case TOKEN_IF: {
            if (thirdType != typeBool) {
                Token fakeAs = Token();
                fakeAs.type = TOKEN_AS;
                fakeAs.line = expression.operand3->token.line;
                expression.operand3 = binaryNode(fakeAs, expression.operand3, 
                        typeNode(typeBool, fakeAs));
                expression.operand3->returnType = typeBool;
            }

            Type returnType = firstType;

            if (firstType != secondType) {
                returnType = firstType.lca(secondType);

                if(firstType != returnType) {
                    Token fakeAs = Token();
                    fakeAs.type = TOKEN_AS;
                    fakeAs.line = expression.operand1->token.line;
                    expression.operand1 = binaryNode(fakeAs, expression.operand1, 
                            typeNode(returnType, fakeAs));
                    expression.operand1->returnType = returnType;
                }

                if(secondType != returnType) {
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
        case TOKEN_VAR_DEC: {
            printf("Checking Var Dec types\n");
            uint8_t thirdTag = getTypeTag(thirdType);
            uint8_t firstTag = getTypeTag(firstType);
            printf("Tags: %d and %d\n", firstTag, thirdTag);

            if(canConvertImplicit(thirdTag, firstTag)) {
                if(firstTag != thirdTag) {
                    Token fakeAs = Token();
                    fakeAs.type = TOKEN_AS;
                    fakeAs.line = expression.operand3->token.line;
                    expression.operand3 = binaryNode(fakeAs, expression.operand3, 
                            typeNode(thirdType, fakeAs));
                    expression.operand3->returnType = thirdType;
                }

                return firstType;
            }
            else {
                char* errorMessage;
                strcpy(errorMessage, "Cannot implicitly convert value of type ");
                strcat(errorMessage, thirdType.name);
                strcat(errorMessage, " to type ");
                strcat(errorMessage, firstType.name);
                strcat(errorMessage, ".");
                errorAt(&expression.token, errorMessage);

                return typeError;
            }
        }
    }

    return typeError;
}

static Type typeCheckStatement(ASTNode& expression, StringDeduplicator& stringDeduplicator,
        vector<VarType>& globalTypes) {
    switch(expression.nodeType) {
        case AST_LITERAL: {
            expression.returnType = typeCheckLiteral(expression);
            return expression.returnType;
        }
        case AST_IDENTIFIER: {
            expression.returnType = typeCheckIdentifier(expression, stringDeduplicator,
                    globalTypes);
            return expression.returnType;
        }
        case AST_TYPE: {
            expression.returnType = typeCheckType(expression);
            return expression.returnType;
        }
        case AST_UNARY: {
            expression.returnType = typeCheckUnary(expression, stringDeduplicator,
                    globalTypes);
            return expression.returnType;
        }
        case AST_BINARY: {
            expression.returnType = typeCheckBinary(expression, stringDeduplicator,
                    globalTypes);
            return expression.returnType;
        }
        case AST_TERNARY: {
            expression.returnType = typeCheckTernary(expression, stringDeduplicator,
                    globalTypes);
            return expression.returnType;
        }
    }

    errorAt(&expression.token, "Unexpected expression. (Compiler malfunction!)");
    return typeError;
}

static void compileStatement(ASTNode* expression, StringDeduplicator& stringDeduplicator,
        vector<Value>& varStackPositions);

static void compileLiteral(ASTNode* expression, StringDeduplicator& stringDeduplicator,
        vector<Value>& varStackPositions) {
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
            emitConstant(createString(expression->token.start, stringDeduplicator), expression->token.line);
            delete[] expression->token.start;
            break;
        }
        case TOKEN_NUMBER: {
            if(expression->token.start == nullptr) {
                if(expression->token.length == 0) {
                    emitConstant(newIntValue(0), expression->token.line);
                }
                else {
                    emitConstant(newFloatValue(0.0f), expression->token.line);
                }
                return;
            }
            
            char* string = expression->token.asString();
            emitConstant(newNumberValue(string), expression->token.line);
            delete[] string;
            break;
        }
    }
}

static void compileIdentifier(ASTNode* expression, StringDeduplicator& stringDeduplicator,
        vector<Value>& varStackPositions) {
    Value nameString = getString(expression->token.asString(), stringDeduplicator);

    int64_t varStackPosition = -1;

    for(int i = varStackPositions.size() - 1; i >= 0; i--) {
        if(varStackPositions[i].bytes == nameString.bytes) {
            varStackPosition = i * 3 + 2;
            break;
        }
    }

    int line = expression->token.line;
    emitConstant(newIntValue(varStackPosition), line);
}

static void compileUnary(ASTNode* expression, StringDeduplicator& stringDeduplicator,
        vector<Value>& varStackPositions) {
    Type inputType = expression->operand1->returnType;

    compileStatement(expression->operand1, stringDeduplicator, varStackPositions);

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
        case TOKEN_PRINT: {
            emitByte(OP_PRINT, expression->token.line);
            return;
        }
        case TOKEN_POP: {
            emitByte(OP_POP, expression->token.line);
            return;
        }
        case TOKEN_VAR_GET: {
            if(inputType.inPlace) {
                emitByte(OP_GET_IN_PLACE, expression->token.line);
            }
            else {
                emitByte(OP_GET_STRING, expression->token.line);
            }
            
            return;
        }
    }
}

static void compileBinary(ASTNode* expression, StringDeduplicator& stringDeduplicator,
        vector<Value>& varStackPositions) {
    Type returnType = expression->returnType;
    Type leftType = expression->operand1->returnType;
    int line = expression->token.line;

    compileStatement(expression->operand1, stringDeduplicator, varStackPositions);
    compileStatement(expression->operand2, stringDeduplicator, varStackPositions);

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
            if(leftType == typeInt) emitByte(OP_EQUAL_INT, line);
            else if(leftType == typeFloat) emitByte(OP_EQUAL_FLOAT, line);
            else if(leftType == typeString) emitByte(OP_EQUAL_STRING, line);
            else if(leftType == typeNumber || leftType == typeAny) emitByte(OP_EQUAL_TAGGED, line);
            else printf("Failed to find type for equality check!\n");
            return;
        }
        case TOKEN_NOT_EQUAL: {
            if(leftType == typeInt) {
                emitByte(OP_EQUAL_INT, line);
                emitByte(OP_NOT_INT, line);
            }
            else if(leftType == typeFloat) {
                emitByte(OP_EQUAL_FLOAT, line);
                emitByte(OP_NOT_INT, line);
            }
            else if(leftType == typeString) {
                emitByte(OP_EQUAL_STRING, line);
                emitByte(OP_NOT_INT, line);
            }
            else if(leftType == typeNumber || leftType == typeAny) {
                emitByte(OP_EQUAL_TAGGED, line);
                emitByte(OP_NOT_INT, line);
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
            if(leftType == typeInt) {
                emitByte(OP_GREATER_INT, line);
                emitByte(OP_NOT_INT, line);
            }
            else if(leftType == typeFloat) {
                emitByte(OP_GREATER_FLOAT, line);
                emitByte(OP_NOT_INT, line);
            }
            else if(leftType == typeNumber || leftType == typeAny) {
                emitByte(OP_GREATER_TAGGED, line);
                emitByte(OP_NOT_INT, line);
            }
            else printf("Failed to find type for less than or equal to!\n");
            return;
        }
        case TOKEN_GREATER_EQUAL: {
            if(leftType == typeInt) {
                emitByte(OP_LESS_INT, line);
                emitByte(OP_NOT_INT, line);
            }
            else if(leftType == typeFloat) {
                emitByte(OP_LESS_FLOAT, line);
                emitByte(OP_NOT_INT, line);
            }
            else if(leftType == typeNumber || leftType == typeAny) {
                emitByte(OP_LESS_TAGGED, line);
                emitByte(OP_NOT_INT, line);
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
            if(leftType == returnType) {
                return;
            }
            
            if(returnType == typeAny || returnType == typeNumber) {
                if(leftType == typeAny || leftType == typeNumber) {
                    return;
                }

                Type tagType = leftType;

                if(returnType == typeNumber && !leftType.isInstanceOf(typeNumber)) {
                    if(leftType == typeBool) {
                        emitByte(OP_CONVERT_STATIC, expression->token.line);
                        emitByte(getTypeTag(typeBool), expression->token.line);
                        emitByte(getTypeTag(typeChar), expression->token.line);
                        tagType = typeChar;
                    }
                    else {
                        char* errorMessage = new char[29 + strlen(leftType.name)];
                        strcpy(errorMessage, "Cannot convert ");
                        strcat(errorMessage, leftType.name);
                        strcpy(errorMessage, " to number.");

                        errorAt(&expression->token, errorMessage);
                        delete[] errorMessage;
                        return;
                    }
                }
                emitByte(OP_TAG, expression->token.line);
                emitByte(getTypeTag(tagType), expression->token.line);
                return;
            }
            else if(leftType == typeAny || leftType == typeNumber) {
                emitByte(OP_DETAG_AS, expression->token.line);
                emitByte(getTypeTag(returnType), expression->token.line);
                return;
            }
            else {
                emitByte(OP_CONVERT_STATIC, expression->token.line);
                emitByte(getTypeTag(leftType), expression->token.line);
                emitByte(getTypeTag(returnType), expression->token.line);
                return;
            }
            printf("Failed to find type for as! (start type: %s, return type: %s)\n", 
                    leftType.name, returnType.name);
            return;
        }
        case TOKEN_EQUAL: {
            emitByte(OP_SET, line);
            return;
        }
    }
}

static void compileTernary(ASTNode* expression, StringDeduplicator& stringDeduplicator,
        vector<Value>& varStackPositions) {
    switch(expression->token.type) {
        case TOKEN_IF: {
            compileStatement(expression->operand1, stringDeduplicator, varStackPositions);
            compileStatement(expression->operand2, stringDeduplicator, varStackPositions);
            compileStatement(expression->operand3, stringDeduplicator, varStackPositions);

            emitByte(OP_TERNARY, expression->token.line);
            break;
        }
        case TOKEN_VAR_DEC: {
            Value nameString = getString(expression->operand2->token.asString(), stringDeduplicator);
            varStackPositions.push_back(nameString);

            emitConstant(Value((char) getTypeTag(expression->operand1->returnType)),
                    expression->token.line);
            emitConstant(nameString, expression->token.line);
            compileStatement(expression->operand3, stringDeduplicator, varStackPositions);

            delete expression->operand1;
            delete expression->operand2;
            break;
        }
    }
}

static void compileStatement(ASTNode* expression, StringDeduplicator& stringDeduplicator,
        vector<Value>& varStackPositions) {
    switch(expression->nodeType) {
        case AST_LITERAL: {
            compileLiteral(expression, stringDeduplicator, varStackPositions);
            break;
        }
        case AST_IDENTIFIER: {
            compileIdentifier(expression, stringDeduplicator, varStackPositions);
            break;
        }
        case AST_UNARY: {
            compileUnary(expression, stringDeduplicator, varStackPositions);
            break;
        }
        case AST_BINARY: {
            compileBinary(expression, stringDeduplicator, varStackPositions);
            break;
        }
        case AST_TERNARY: {
            compileTernary(expression, stringDeduplicator, varStackPositions);
            break;
        }
    }

    delete expression;
}

bool compile(const char* source, Chunk* chunk, StringDeduplicator& stringDeduplicator) {
    getScanner() = Scanner(source);

    parser = Parser();
    currentChunk = chunk;

    advance();
    advance();
    vector<ASTNode*> statementsList = getStatements(stringDeduplicator);

    if(parser.hadError) {
        endCompile();
        return false;
    }

    vector<VarType> globalTypes = {};
    vector<Value> varStackPositions = {};

    printf("AST: \n");
    for(int i = 0; i < statementsList.size(); i++) {
        if(!parser.hadError) {
            typeCheckStatement(*statementsList[i], stringDeduplicator, globalTypes);
        }
        if(!parser.hadError) {
            statementsList[i]->print();
            printf("\n");
            compileStatement(statementsList[i], stringDeduplicator, varStackPositions);
        }
    }

    consume(TOKEN_EOF, "Expected end of expression.");
    endCompile();

    return !parser.hadError;
}