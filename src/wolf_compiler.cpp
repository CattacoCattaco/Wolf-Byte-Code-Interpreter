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

vector<Object*> compilerObjects = {};

ASTNode* literalNode(Token valueToken) {
    return new TokenNode(AST_LITERAL, valueToken, &typeVoid);
}

ASTNode* identifierNode(Token identifierToken) {
    return new TokenNode(AST_IDENTIFIER, identifierToken, &typeVoid);
}

ASTNode* typeNode(Token typeToken, vector<ASTNode*> typeParameters) {
    return new TypeNode(typeToken, &typeVoid, typeParameters);
}

ASTNode* typeNode(Type* type, Token fakeToken) {
    Token typeToken = Token();
    typeToken.type = TOKEN_IDENTIFIER;
    typeToken.length = strlen(type->name);
    typeToken.start = type->name;
    typeToken.line = fakeToken.line;

    vector<ASTNode*> typeParameters = {};
    for(int i = 0; i < type->typeParams.size(); i++) {
        typeParameters.push_back(typeNode(type->typeParams[i], fakeToken));
    }

    return new TypeNode(typeToken, &typeVoid, typeParameters);
}

ASTNode* statementTokenNode(Token statementToken) {
    return new TokenNode(AST_STATEMENT_TOKEN, statementToken, &typeVoid);
}

ASTNode* returnNode(Token opToken, ASTNode* returnValue) {
    return new ReturnNode(opToken, &typeVoid, returnValue);
}

ASTNode* unaryNode(Token opToken, ASTNode* operand) {
    return new UnaryNode(opToken, &typeVoid, operand);
}

ASTNode* binaryNode(Token opToken, ASTNode* left, ASTNode* right) {
    return new BinaryNode(opToken, &typeVoid, left, right);
}

ASTNode* accessNode(Token dotToken, ASTNode* left, ASTNode* right) {
    return new AccessNode(dotToken, &typeVoid, left, right);
}

ASTNode* shortCircuitNode(Token opToken, ASTNode* left, ASTNode* right) {
    return new ShortCircuitNode(opToken, &typeVoid, left, right);
}

ASTNode* callNode(Token parenToken, ASTNode* callable, vector<ASTNode*> args) {
    return new CallNode(parenToken, &typeVoid, callable, args);
}

ASTNode* initializerNode(Token newToken, ASTNode* classNode, vector<ASTNode*> args) {
    return new InitializerNode(newToken, &typeVoid, classNode, args);
}

ASTNode* varDecNode(Token opToken, ASTNode* varTypeNode, ASTNode* nameNode, ASTNode* initializerNode,
        bool isConst) {
    if(isConst) {
        Token constToken = varTypeNode->token;
        constToken.type = TOKEN_CONST;

        ASTNode* constTypeNode = typeNode(constToken, {varTypeNode});

        return new VarDecNode(opToken, &typeVoid, constTypeNode, nameNode, initializerNode);
    }
    else {
        return new VarDecNode(opToken, &typeVoid, varTypeNode, nameNode, initializerNode);
    }
}

ASTNode* blockNode(Token colonToken, vector<ASTNode*> statements, uint8_t depth) {
    return new BlockNode(colonToken, &typeVoid, statements, depth);
}

ASTNode* funcNode(Token parenToken, ASTNode* returnTypeNode, vector<ASTNode*> paramTypeNodes,
        vector<ASTNode*> paramNameNodes, ASTNode* nameNode, ASTNode* block) {
    return new FuncNode(parenToken, &typeVoid, returnTypeNode, paramTypeNodes, paramNameNodes, nameNode,
            block);
}

ASTNode* ifNode(Token ifToken, ASTNode* condition, ASTNode* trueBlock, ASTNode* falseBlock) {
    return new IfNode(ifToken, &typeVoid, condition, trueBlock, falseBlock);
}

ASTNode* whileNode(Token whileToken, ASTNode* condition, ASTNode* block) {
    return new WhileNode(whileToken, &typeVoid, condition, block);
}

ASTNode* forInRangeNode(Token forToken, ASTNode* varType, ASTNode* varName, vector<ASTNode*> rangeArgs,
        ASTNode* block) {
    return new ForInRangeNode(forToken, &typeVoid, varType, varName, rangeArgs, block);
}

ASTNode* classOrStructNode(Token prenameToken, ASTNode* nameNode, vector<ASTNode*> members) {
    return new ClassOrStructNode(prenameToken, &typeVoid, nameNode, members);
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

typedef ASTNode* (*PrefixParseFn)(StringDeduplicator&);
typedef ASTNode* (*InfixParseFn)(ASTNode*, StringDeduplicator&);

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
        typeStringMatcher.addString("const", &typeConst);
        typeStringMatcher.addString("void", &typeVoid);
        typeStringMatcher.addString("error", &typeError);
        typeStringMatcher.addString("nullable", &typeNullable);
        typeStringMatcher.addString("Callable", &typeCallable);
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
    currentChunk->writeByte(0, parser.previous.line);
    currentChunk->writeByte(0, parser.previous.line);
}

static void emitByte(uint8_t byte, int line) {
    currentChunk->writeByte(byte, line);
}

static void emitConstant(Value value, int line, bool isObject) {
    currentChunk->writeConstant(value, line, isObject);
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
            case TOKEN_BREAK:
            case TOKEN_CONTINUE:
            case TOKEN_PRINT:
            case TOKEN_RETURN: {
                return;
            }
        }

        advance();
    }
}

static bool typeExists(const char* name) {
    return parser.typeStringMatcher.checkResult(name, &typeError) != &typeError;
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

static bool matchesFuncSignature(Token identifierToken, vector<WolfCallable*> funcSignatures,
        StringDeduplicator& stringDeduplicator, ClassTypeDef* classDef) {
    Value identifierName = getString(identifierToken.asString(), stringDeduplicator);

    for(int i = funcSignatures.size() - 1; i >= 0; i--) {
        if(funcSignatures[i]->name == (String*) identifierName.object) {
            return true;
        }
    }

    for(int i = nativeCallables.size() - 1; i >= 0; i--) {
        if(nativeCallables[i].name == (String*) identifierName.object) {
            return true;
        }
    }

    if(classDef != nullptr) {
        for(int i = classDef->functionDefinitions.size() - 1; i >= 0; i--) {
            if(classDef->functionDefinitions[i]->name == identifierName.object) {
                return true;
            }
        }
    }

    return false;
}

static ASTNode* expression(StringDeduplicator& stringDeduplicator);
static ParseRule* getRule(TokenType tokenType);
static ASTNode* parsePrecedence(Precedence precedence, StringDeduplicator& stringDeduplicator);

static ASTNode* literal(StringDeduplicator& stringDeduplicator) {
    return literalNode(parser.previous);
}

static ASTNode* identifier(StringDeduplicator& stringDeduplicator) {
    Token getToken = Token();
    getToken.type = TOKEN_VAR_GET;
    getToken.line = parser.previous.line;
    getToken.length = 0;

    return unaryNode(getToken, identifierNode(parser.previous));
}

static ASTNode* type(const char* errorMessage) {
    Token typeToken = parser.current;
    consume(TOKEN_IDENTIFIER, errorMessage);

    vector<ASTNode*> parameterNodes = {};
    if(parser.current.type == TOKEN_LEFT_BRACE) {
        advance();
        parameterNodes.push_back(type("Expected type parameter after '{'"));

        while(parser.current.type == TOKEN_COMMA) {
            advance();

            if(parser.current.type != TOKEN_RIGHT_BRACE) {
                parameterNodes.push_back(type("Missing type parameter"));
            }
        }

        consume(TOKEN_RIGHT_BRACE, "Expected closing '}' after type parameters");
    }

    return typeNode(typeToken, parameterNodes);
}

static ASTNode* grouping(StringDeduplicator& stringDeduplicator) {
    ASTNode* grouped = expression(stringDeduplicator);
    consume(TOKEN_RIGHT_PAREN, "(Unclosed parentheses) Expected closing ')' after expression");
    return grouped;
}

static ASTNode* call(ASTNode* left, StringDeduplicator& stringDeduplicator) {
    Token parenToken = parser.previous;

    vector<ASTNode*> args = {};

    while(parser.current.type != TOKEN_RIGHT_PAREN) {
        args.push_back(expression(stringDeduplicator));

        if(parser.current.type == TOKEN_COMMA) {
            advance();
        }
        else {
            break;
        }
    }

    consume(TOKEN_RIGHT_PAREN, "(Unclosed parentheses) Expected closing ')' after function arguments");

    return callNode(parenToken, left, args);
}

static ASTNode* dot(ASTNode* left, StringDeduplicator& stringDeduplicator) {
    Token dotToken = parser.previous;
    
    if(left->nodeType != AST_UNARY) {
        errorAt(&left->token, "Expected identifier before dot\n");
        return nullptr;
    }

    UnaryNode* leftUnary = (UnaryNode*) left;

    if(leftUnary->inner == nullptr || leftUnary->token.type != TOKEN_VAR_GET 
            || leftUnary->inner->nodeType != AST_IDENTIFIER) {
        errorAt(&leftUnary->token, "Expected identifier before dot\n");
        return nullptr;
    }

    if(parser.current.type == TOKEN_NEW) {
        Token newToken = parser.current;
        advance();

        consume(TOKEN_LEFT_PAREN, "Expected opening '(' before initializer arguments");

        vector<ASTNode*> args = {};

        while(parser.current.type != TOKEN_RIGHT_PAREN) {
            args.push_back(expression(stringDeduplicator));

            if(parser.current.type == TOKEN_COMMA) {
                advance();
            }
            else {
                break;
            }
        }

        consume(TOKEN_RIGHT_PAREN, "(Unclosed parentheses) Expected closing ')' after initializer"
                                    " arguments");
        
        return initializerNode(newToken, leftUnary, args);
    }
    else if(parser.current.type == TOKEN_IDENTIFIER) {
        Token identifierToken = parser.current;
        advance();

        Token getToken = Token();
        getToken.type = TOKEN_VAR_GET;
        getToken.line = parser.previous.line;
        getToken.length = 0;

        return unaryNode(getToken, accessNode(dotToken, leftUnary, identifierNode(identifierToken)));
    }
    else {
        errorAtCurrent("Expected identifier or new after dot");
        return nullptr;
    }
}

static ASTNode* unaryPrefix(StringDeduplicator& stringDeduplicator) {
    Token opToken = parser.previous;

    ASTNode* operand = parsePrecedence(PREC_UNARY, stringDeduplicator);

    return unaryNode(opToken, operand);
}

static ASTNode* postfix(ASTNode* left, StringDeduplicator& stringDeduplicator) {
    Token opToken = parser.previous;

    if(left->nodeType != AST_UNARY) {
        errorAt(&left->token, "Expected identifier before assignment\n");
        return nullptr;
    }

    UnaryNode* leftUnary = (UnaryNode*) left;

    if(leftUnary->inner == nullptr || leftUnary->token.type != TOKEN_VAR_GET 
            || leftUnary->inner->nodeType != AST_IDENTIFIER) {
        errorAt(&leftUnary->token, "Expected identifier before assignment\n");
        return nullptr;
    }

    TokenNode* newLeft = (TokenNode*) leftUnary->inner->duplicate();

    switch(opToken.type) {
        case TOKEN_INCREMENT:
        case TOKEN_DECREMENT: {
            Token equalToken = opToken;
            equalToken.type = TOKEN_EQUAL;

            Token nonPostfixToken = opToken;
            if(opToken.type == TOKEN_INCREMENT) {
                nonPostfixToken.type = TOKEN_PLUS;
            }
            else {
                nonPostfixToken.type = TOKEN_MINUS;
            }

            Token oneToken = Token();
            oneToken.line = opToken.line;
            oneToken.type = TOKEN_NUMBER;
            oneToken.length = 2;
            oneToken.start = nullptr;

            ASTNode* oneLiteral = literalNode(oneToken);

            ASTNode* valueNode = binaryNode(nonPostfixToken, leftUnary, oneLiteral);

            return binaryNode(equalToken, newLeft, valueNode);
        }
    }

    errorAt(&opToken, "Unexpected postfix operator\n");
    return nullptr;
}

static ASTNode* conversion(ASTNode* left, StringDeduplicator& stringDeduplicator) {
    Token asToken = parser.previous;

    ASTNode* right = type("Expected type after as.");

    return binaryNode(asToken, left, right);
}

static ASTNode* assignment(ASTNode* left, StringDeduplicator& stringDeduplicator) {
    Token opToken = parser.previous;

    if(left->nodeType != AST_UNARY) {
        errorAt(&left->token, "Expected identifier before assignment\n");
        return nullptr;
    }

    UnaryNode* leftUnary = (UnaryNode*) left;

    if(leftUnary->inner == nullptr || leftUnary->token.type != TOKEN_VAR_GET 
            || (leftUnary->inner->nodeType != AST_IDENTIFIER
            && leftUnary->inner->nodeType != AST_ACCESS)) {
        errorAt(&leftUnary->token, "Expected identifier before assignment\n");
        return nullptr;
    }

    ASTNode* right = parsePrecedence(PREC_ASSIGNMENT, stringDeduplicator);

    if(opToken.type != TOKEN_EQUAL) {
        Token nonassignmentToken = getNonassignmentToken(opToken);
        if(nonassignmentToken.type == TOKEN_AND) {
            Token notToken = nonassignmentToken;
            notToken.type = TOKEN_NOT;
            ASTNode* condition = unaryNode(notToken, left->duplicate());
            right = ifNode(nonassignmentToken, condition, left->duplicate(), right);
        }
        else if(nonassignmentToken.type == TOKEN_OR) {
            right = ifNode(nonassignmentToken, left->duplicate(), left->duplicate(), right);
        }
        else {
            right = binaryNode(nonassignmentToken, left->duplicate(), right);
        }
        opToken.type = TOKEN_EQUAL;
    }

    TokenNode* newLeft = (TokenNode*) leftUnary->inner;
    
    delete leftUnary;

    return binaryNode(opToken, newLeft, right);
}

static ASTNode* binary(ASTNode* left, StringDeduplicator& stringDeduplicator) {
    Token opToken = parser.previous;
    ParseRule* rule = getRule(opToken.type);

    ASTNode* right = parsePrecedence((Precedence)(rule->precedence + 1), stringDeduplicator);

    return binaryNode(opToken, left, right);
}

static ASTNode* shortCircuit(ASTNode* left, StringDeduplicator& stringDeduplicator) {
    Token opToken = parser.previous;

    ParseRule* rule = getRule(opToken.type);

    ASTNode* right = parsePrecedence((Precedence)(rule->precedence + 1), stringDeduplicator);

    return shortCircuitNode(opToken, left, right);
}

static ASTNode* ternary(ASTNode* trueResult, StringDeduplicator& stringDeduplicator) {
    Token ifToken = parser.previous;

    ASTNode* condition = parsePrecedence(PREC_TERNARY, stringDeduplicator);

    consume(TOKEN_ELSE, "Expected else token for ternary operator");

    ASTNode* falseResult = parsePrecedence(PREC_TERNARY, stringDeduplicator);

    return ifNode(ifToken, condition, trueResult, falseResult);
}

static ASTNode* block(StringDeduplicator& stringDeduplicator, uint8_t depth, bool isFunc);

static ASTNode* lambda(StringDeduplicator& stringDeduplicator) {
    Token lambdaToken = parser.previous;

    ASTNode* typeNode = type("Expected lambda return type");

    consume(TOKEN_LEFT_PAREN, "Expected lambda parameters");

    vector<ASTNode*> paramTypeNodes = {};
    vector<ASTNode*> paramNameNodes = {};

    while(parser.current.type != TOKEN_RIGHT_PAREN) {
        ASTNode* paramTypeNode = type("Expected parameter type");

        if(paramTypeNode == nullptr) {
            return nullptr;
        }

        paramTypeNodes.push_back(paramTypeNode);

        ASTNode* paramNameNode = identifierNode(parser.current);

        consume(TOKEN_IDENTIFIER, "Expected parameter name");

        paramNameNodes.push_back(paramNameNode);

        if(parser.current.type == TOKEN_COMMA) {
            advance();
        }
        else {
            break;
        }
    }

    consume(TOKEN_RIGHT_PAREN, "Expected closing parenthases after lambda arguments");

    ASTNode* blockNode = block(stringDeduplicator, 1, true);

    return funcNode(lambdaToken, typeNode, paramTypeNodes, paramNameNodes, nullptr, blockNode);
}

ParseRule rules[] = {
    [TOKEN_LEFT_PAREN] = {grouping, call, PREC_CALL},
    [TOKEN_RIGHT_PAREN] = {},
    [TOKEN_LEFT_BRACKET] = {},
    [TOKEN_RIGHT_BRACKET] = {},
    [TOKEN_LEFT_BRACE] = {},
    [TOKEN_RIGHT_BRACE] = {},
    [TOKEN_COMMA] = {},
    [TOKEN_DOT] = {nullptr, dot, PREC_CALL},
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
    [TOKEN_INCREMENT] = {nullptr, postfix, PREC_UNARY},
    [TOKEN_MINUS] = {unaryPrefix, binary, PREC_TERM},
    [TOKEN_MINUS_EQUAL] = {nullptr, assignment, PREC_ASSIGNMENT},
    [TOKEN_DECREMENT] = {nullptr, postfix, PREC_UNARY},
    [TOKEN_STAR] = {nullptr, binary, PREC_FACTOR},
    [TOKEN_STAR_EQUAL] = {nullptr, assignment, PREC_ASSIGNMENT},
    [TOKEN_EXPONENT] = {nullptr, binary, PREC_EXP},
    [TOKEN_EXPONENT_EQUAL] = {nullptr, assignment, PREC_ASSIGNMENT},
    [TOKEN_SLASH] = {nullptr, binary, PREC_FACTOR},
    [TOKEN_SLASH_EQUAL] = {nullptr, assignment, PREC_ASSIGNMENT},
    [TOKEN_BIT_AND] = {nullptr, binary, PREC_BITWISE},
    [TOKEN_BIT_AND_EQUAL] = {nullptr, assignment, PREC_ASSIGNMENT},
    [TOKEN_AND] = {nullptr, shortCircuit, PREC_BOOL},
    [TOKEN_AND_EQUAL] = {nullptr, assignment, PREC_ASSIGNMENT},
    [TOKEN_BIT_OR] = {nullptr, binary, PREC_BITWISE},
    [TOKEN_BIT_OR_EQUAL] = {nullptr, assignment, PREC_ASSIGNMENT},
    [TOKEN_OR] = {nullptr, shortCircuit, PREC_BOOL},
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
    [TOKEN_CONST] = {},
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
    [TOKEN_IN] = {},
    [TOKEN_RANGE] = {},
    [TOKEN_LAMBDA] = {lambda, nullptr, PREC_UNARY},
    [TOKEN_CLASS] = {},
    [TOKEN_STRUCT] = {},
    [TOKEN_NEW] = {},
    [TOKEN_POP] = {},
    [TOKEN_VAR_DEC] = {},
    [TOKEN_VAR_GET] = {},
    [TOKEN_ERROR] = {},
    [TOKEN_EOF] = {},
};

static ParseRule* getRule(TokenType tokenType) {
    return &rules[tokenType];
}

static ASTNode* parsePrecedence(Precedence precedence, StringDeduplicator& stringDeduplicator) {
    advance();
    PrefixParseFn prefixRule = getRule(parser.previous.type)->prefix;
    if(prefixRule == nullptr) {
        error("Expression expected");
        return nullptr;
    }

    ASTNode* left = prefixRule(stringDeduplicator);

    while(precedence <= getRule(parser.current.type)->precedence) {
        advance();
        InfixParseFn infixRule = getRule(parser.previous.type)->infix;
        left = infixRule(left, stringDeduplicator);
    }

    return left;
}

static ASTNode* expression(StringDeduplicator& stringDeduplicator) {
    return parsePrecedence(PREC_ASSIGNMENT, stringDeduplicator);
}

static ASTNode* statement(StringDeduplicator& stringDeduplicator) {
    switch(parser.current.type) {
        case TOKEN_PRINT: {
            Token printToken = parser.current;
            advance();
            consume(TOKEN_LEFT_PAREN, "Expected token '(' after print instruction");
            ASTNode* printStatement = unaryNode(printToken, expression(stringDeduplicator));
            consume(TOKEN_RIGHT_PAREN, "Expected token ')' after print instruction");
            return printStatement;
        }
        case TOKEN_BREAK:
        case TOKEN_CONTINUE: {
            advance();
            return statementTokenNode(parser.previous);
        }
        case TOKEN_RETURN: {
            advance();
            Token returnToken = parser.previous;

            if(parser.current.type == TOKEN_NEW_LINE) {
                return returnNode(returnToken, nullptr);
            }
            else {
                return returnNode(returnToken, expression(stringDeduplicator));
            }
        }
        default: {
            Token popToken = Token();
            popToken.start = parser.current.start;
            popToken.length = 0;
            popToken.line = parser.current.line;
            popToken.type = TOKEN_POP;
            ASTNode* expressionStatement = unaryNode(popToken, expression(stringDeduplicator));
            return expressionStatement;
        }
    }

    return nullptr;
}

static Type* typeCheckType(ASTNode* expression);

static vector<ASTNode*> getStatements(StringDeduplicator& stringDeduplicator, uint8_t depth);

static ASTNode* declaration(StringDeduplicator& stringDeduplicator, uint8_t depth);

static ASTNode* block(StringDeduplicator& stringDeduplicator, uint8_t depth, bool isFunc) {
    Token colonToken = parser.current;
    consume(TOKEN_COLON, "Expected colon at start of block.");

    depth++;

    vector<ASTNode*> statements = {};

    if(parser.current.type == TOKEN_NEW_LINE) {
        while(parser.current.type != TOKEN_END && parser.current.type != TOKEN_EOF
                && parser.current.type != TOKEN_CONTINUE && parser.current.type != TOKEN_BREAK
                && parser.current.type != TOKEN_RETURN) {
            while(parser.current.type == TOKEN_NEW_LINE) {
                advance();
            }

            if(parser.current.type == TOKEN_EOF || parser.current.type == TOKEN_END
                    || parser.current.type == TOKEN_CONTINUE || parser.current.type == TOKEN_BREAK
                    || parser.current.type == TOKEN_RETURN) {
                break;
            }

            ASTNode* nextStatement = declaration(stringDeduplicator, depth);
            statements.push_back(nextStatement);

            if(parser.panicMode) {
                escapePanicMode();
            }

            if(parser.current.type == TOKEN_EOF || parser.current.type == TOKEN_END
                    || parser.current.type == TOKEN_CONTINUE || parser.current.type == TOKEN_BREAK
                    || parser.current.type == TOKEN_RETURN) {
                break;
            }
            else {
                consume(TOKEN_NEW_LINE, "Expected new line after statement.");
            }
        }
        
        if(isFunc && parser.current.type != TOKEN_RETURN) {
            errorAtCurrent("Function blocks must end with a return statement");
        }

        if(parser.current.type == TOKEN_CONTINUE || parser.current.type == TOKEN_BREAK
                || parser.current.type == TOKEN_RETURN) {
            ASTNode* nextStatement = declaration(stringDeduplicator, depth);
            statements.push_back(nextStatement);
        }
        else {
            consume(TOKEN_END, "Expected 'end' at end of block");
        }

        return blockNode(colonToken, statements, depth);
    }
    else {
        statements.push_back(statement(stringDeduplicator));

        return blockNode(colonToken, statements, depth);
    }
}

static ASTNode* varOrFuncDeclaration(StringDeduplicator& stringDeduplicator, uint8_t depth, bool isConst,
        bool inClassBody) {
    Token decToken = Token();
    decToken.type = TOKEN_VAR_DEC;
    decToken.length = 0;
    decToken.start = parser.current.start;
    decToken.line = parser.current.line;
 
    ASTNode* typeNode = type("Expected type in declaration");

    consume(TOKEN_IDENTIFIER, "Expected variable or function name");
    Token name = parser.previous;
    compilerObjects.push_back(createString(name.asString(), stringDeduplicator).object);
    ASTNode* nameNode = identifierNode(name);

    if(parser.current.type == TOKEN_EQUAL) {
        advance();

        ASTNode* initializerNode = expression(stringDeduplicator);
        return varDecNode(decToken, typeNode, nameNode, initializerNode, isConst);
    }
    else if(parser.current.type == TOKEN_LEFT_PAREN) {
        if(isConst) {
            errorAtCurrent("Cannot use const keyword when defining a function");
        }

        if(depth > 0 && !inClassBody) {
            errorAtCurrent("Cannot define function within block");
        }

        depth = 1;

        Token parenToken = parser.current;

        advance();

        vector<ASTNode*> paramTypeNodes = {};
        vector<ASTNode*> paramNameNodes = {};

        while(parser.current.type != TOKEN_RIGHT_PAREN) {
            ASTNode* paramTypeNode = type("Expected parameter type");

            if(paramTypeNode == nullptr) {
                return nullptr;
            }

            paramTypeNodes.push_back(paramTypeNode);

            ASTNode* paramNameNode = identifierNode(parser.current);

            consume(TOKEN_IDENTIFIER, "Expected parameter name");

            paramNameNodes.push_back(paramNameNode);

            if(parser.current.type == TOKEN_COMMA) {
                advance();
            }
            else {
                break;
            }
        }

        consume(TOKEN_RIGHT_PAREN, "Expected closing parenthases after function arguments");

        ASTNode* blockNode = block(stringDeduplicator, depth, true);

        return funcNode(parenToken, typeNode, paramTypeNodes, paramNameNodes, nameNode, blockNode);
    }
    else {
        if(isConst) {
            errorAtCurrent("Constants must be initialized");
        }

        return varDecNode(decToken, typeNode, nameNode, nullptr, isConst);
    }
}

static ASTNode* ifStatement(StringDeduplicator& stringDeduplicator, uint8_t depth) {
    Token ifToken = parser.current;
    advance();

    ASTNode* condition = expression(stringDeduplicator);

    ASTNode* successBlock = block(stringDeduplicator, depth, false);

    while(parser.current.type == TOKEN_NEW_LINE && (parser.future.type == TOKEN_NEW_LINE
            || parser.future.type == TOKEN_ELIF || parser.future.type == TOKEN_ELSE)) {
        advance();
    }

    if(parser.current.type == TOKEN_ELIF) {
        ASTNode* failureBlock = ifStatement(stringDeduplicator, depth);
        return ifNode(ifToken, condition, successBlock, failureBlock);
    }
    else if(parser.current.type == TOKEN_ELSE) {
        advance();
        ASTNode* failureBlock = block(stringDeduplicator, depth, false);
        return ifNode(ifToken, condition, successBlock, failureBlock);
    }

    return ifNode(ifToken, condition, successBlock, nullptr);
}

static ASTNode* whileStatement(StringDeduplicator& stringDeduplicator, uint8_t depth) {
    Token whileToken = parser.current;
    advance();

    ASTNode* condition = expression(stringDeduplicator);

    ASTNode* codeBlock = block(stringDeduplicator, depth, false);

    return whileNode(whileToken, condition, codeBlock);
}

static ASTNode* forStatement(StringDeduplicator& stringDeduplicator, uint8_t depth) {
    Token forToken = parser.current;
    advance();

    ASTNode* varType = type("Expected type for loop variable.");

    consume(TOKEN_IDENTIFIER, "Expected name for loop variable");
    ASTNode* varName = identifierNode(parser.previous);

    consume(TOKEN_IN, "Expected in");

    if(parser.current.type == TOKEN_RANGE) {
        advance();
        consume(TOKEN_LEFT_PAREN, "Expected left paren '(' after range");
        vector<ASTNode*> rangeArgs = {expression(stringDeduplicator)};
        if(parser.current.type == TOKEN_COMMA) {
            advance();
            rangeArgs.push_back(expression(stringDeduplicator));

            if(parser.current.type == TOKEN_COMMA) {
                advance();
                rangeArgs.push_back(expression(stringDeduplicator));
            }
        }
        consume(TOKEN_RIGHT_PAREN, "Expected right paren ')' after range arguments");
        ASTNode* codeBlock = block(stringDeduplicator, depth, false);
        return forInRangeNode(forToken, varType, varName, rangeArgs, codeBlock);
    }
    else {
        errorAtCurrent("Unexpected token after in");
        return nullptr;
    }
}

static ASTNode* classOrStruct(StringDeduplicator& stringDeduplicator, uint8_t depth) {
    Token prenameToken = parser.current;
    advance();

    consume(TOKEN_IDENTIFIER, "Expected variable or function name");
    Token name = parser.previous;
    compilerObjects.push_back(createString(name.asString(), stringDeduplicator).object);
    ASTNode* nameNode = identifierNode(name);

    consume(TOKEN_COLON, "Expected colon after class/struct name");
    consume(TOKEN_NEW_LINE, "Expected new line after block start");

    depth++;

    vector<ASTNode*> members = {};

    while(parser.current.type != TOKEN_END && parser.current.type != TOKEN_EOF) {
        while(parser.current.type == TOKEN_NEW_LINE) {
            advance();
        }

        bool isConst = parser.current.type == TOKEN_CONST;
        if(isConst) advance();

        TokenType currentType = parser.current.type;
        TokenType futureType = parser.future.type;

        bool currentIsValid = currentType == TOKEN_IDENTIFIER;
        bool futureIsValid = futureType == TOKEN_IDENTIFIER || futureType == TOKEN_LEFT_BRACE;

        if(!(currentIsValid && futureIsValid)) {
            errorAtCurrent("Unexpected non-declaration statement in class/struct body");
            return nullptr;
        }

        members.push_back(varOrFuncDeclaration(stringDeduplicator, depth, isConst, true));
        consume(TOKEN_NEW_LINE, "Expected new line after statement");
    }

    consume(TOKEN_END, "Expected end of class/struct");
    if(parser.current.type != TOKEN_EOF) {
        consume(TOKEN_NEW_LINE, "Expected new line after end");
    }

    return classOrStructNode(prenameToken, nameNode, members);
}

static ASTNode* declaration(StringDeduplicator& stringDeduplicator, uint8_t depth) {
    if(parser.current.type == TOKEN_IDENTIFIER) {
        if(parser.future.type == TOKEN_IDENTIFIER || parser.future.type == TOKEN_LEFT_BRACE) {
            return varOrFuncDeclaration(stringDeduplicator, depth, false, false);
        }
        else {
            return statement(stringDeduplicator);
        }
    }
    else if(parser.current.type == TOKEN_CONST) {
        advance();
        return varOrFuncDeclaration(stringDeduplicator, depth, true, false);
    }
    else if(parser.current.type == TOKEN_IF) {
        return ifStatement(stringDeduplicator, depth);
    }
    else if(parser.current.type == TOKEN_FOR) {
        return forStatement(stringDeduplicator, depth);
    }
    else if(parser.current.type == TOKEN_WHILE) {
        return whileStatement(stringDeduplicator, depth);
    }
    else if(parser.current.type == TOKEN_CLASS || parser.current.type == TOKEN_STRUCT) {
        return classOrStruct(stringDeduplicator, depth);
    }
    else {
        return statement(stringDeduplicator);
    }
}

static vector<ASTNode*> getStatements(StringDeduplicator& stringDeduplicator, uint8_t depth) {
    vector<ASTNode*> globalVarDecs = {};
    vector<ASTNode*> statements = {};

    while(parser.current.type != TOKEN_EOF) {
        while(parser.current.type == TOKEN_NEW_LINE) {
            advance();
        }
        
        ASTNode* nextStatement = declaration(stringDeduplicator, depth);
        if(nextStatement != nullptr) {
            if(nextStatement->token.type == TOKEN_VAR_DEC) {
                globalVarDecs.push_back(nextStatement);
            }
            else {
                statements.push_back(nextStatement);
            }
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

    return allStatements;
}

static Type* typeCheckStatement(ASTNode* expression, StringDeduplicator& stringDeduplicator,
        vector<VarType>& varTypes, uint8_t depth, vector<WolfCallable*>& funcSignatures, Type* funcType,
        ClassTypeDef* currentClass);

static Type* typeCheckLiteral(ASTNode* expression) {
    switch(expression->token.type) {
        case TOKEN_TRUE:
        case TOKEN_FALSE: {
            return &typeBool;
        }
        case TOKEN_STRING: {
            return &typeString;
        }
        case TOKEN_NUMBER: {
            if(expression->token.start == nullptr) {
                return expression->token.length % 2 == 0 ? &typeInt : &typeFloat;
            }

            char* string = expression->token.asString();
            Value numValue = newNumberValueAsNum(string);
            delete[] string;
            Type* tagType = ((TaggedValue*) numValue.object)->tagType;
            return tagType;
        }
    }

    errorAt(&expression->token, "Unexpected literal expression. (Compiler malfunction!)");
    return &typeError;
}

static Type* typeCheckIdentifier(ASTNode* expression, StringDeduplicator& stringDeduplicator,
        vector<VarType>& varTypes, vector<WolfCallable*>& funcSignatures, ClassTypeDef* currentClass) {
    Value identifierName = getString(expression->token.asString(), stringDeduplicator);

    if(currentClass != nullptr) {
        if(identifierName.object == getString("self", stringDeduplicator).object) {
            char* className = getString(Value(currentClass->name));
            Type* classType = parser.typeStringMatcher.checkResult(className, &typeError);
            return createOrGetVariation(&typeConst, {classType});
        }
    }

    Type* type = &typeVoid;

    for(int i = varTypes.size() - 1; i >= 0; i--) {
        if(varTypes[i].nameString.object == identifierName.object) {
            type = varTypes[i].type;
            break;
        }
    }

    if(type == &typeVoid) {
        for(int i = funcSignatures.size() - 1; i >= 0; i--) {
            if(funcSignatures[i]->name == identifierName.object) {
                vector<Type*> typeParamTypes = {};
                typeParamTypes.push_back(funcSignatures[i]->returnType);

                for(int j = 0; j < funcSignatures[i]->paramTypes.size(); j++) {
                    typeParamTypes.push_back(funcSignatures[i]->paramTypes[j]);
                }

                return createOrGetVariation(&typeCallable, typeParamTypes);
            }
        }

        for(int i = nativeCallables.size() - 1; i >= 0; i--) {
            if(nativeCallables[i].name == identifierName.object) {
                vector<Type*> typeParamTypes = {};
                typeParamTypes.push_back(nativeCallables[i].returnType);

                for(int j = 0; j < nativeCallables[i].paramTypes.size(); j++) {
                    typeParamTypes.push_back(nativeCallables[i].paramTypes[j]);
                }

                return createOrGetVariation(&typeCallable, typeParamTypes);
            }
        }

        if(currentClass != nullptr) {
            for(int i = currentClass->varNames.size() - 1; i >= 0; i--) {
                if(currentClass->varNames[i] == identifierName.object) {
                    return currentClass->varTypes[i];
                }
            }
            
            for(int i = currentClass->functionDefinitions.size() - 1; i >= 0; i--) {
                if(currentClass->functionDefinitions[i]->name == identifierName.object) {
                    return currentClass->functionDefinitions[i]->type;
                }
            }
        }
    }

    if(type == &typeVoid) {
        char errorMessage[80];
        strcpy(errorMessage, "Identifier '");
        strcat(errorMessage, getString(identifierName));
        strcat(errorMessage, "' does not exist.");
        errorAt(&expression->token, errorMessage);

        return &typeError;
    }

    if(type == &typeError) {
        errorAt(&expression->token, "Error finding identifier type.");
    }

    printf("Type: %s\n", type->name);

    return type;
}

static Type* typeCheckType(ASTNode* expression) {
    TypeNode* typeNode = (TypeNode*) expression;
    Type* type = parser.typeStringMatcher.checkResult(typeNode->token.asString(), &typeError);
    
    if(type == &typeError) {
        char* errorMessage = new char[35];
        strcpy(errorMessage, "Type '");
        strcat(errorMessage, typeNode->token.asString());
        strcat(errorMessage, "' not recognized.");
        errorAt(&typeNode->token, errorMessage);

        delete[] errorMessage;

        return &typeError;
    }

    if(!typeNode->typeParameters.empty()) {
        vector<Type*> typeParams = {};

        for(int i = 0; i < typeNode->typeParameters.size(); i++) {
            ASTNode* typeParameter = typeNode->typeParameters[i];

            if(typeParameter->nodeType != AST_TYPE) {
                errorAt(&typeNode->token, "Expected type as type parameter");
                return &typeError;
            }

            typeParams.push_back(typeCheckType(typeParameter));
        }

        type = createOrGetVariation(type, typeParams);

        if(type->isInstanceOf(&typeError)) {
            errorAt(&typeNode->token, type->name);
            return &typeError;
        }
    }

    return type;
}

static Type* typeCheckStatementToken(ASTNode* expression, Type* funcType) {
    return &typeVoid;
}

static Type* typeCheckReturn(ASTNode* expression, StringDeduplicator& stringDeduplicator,
        vector<VarType>& varTypes, uint8_t depth, vector<WolfCallable*>& funcSignatures, Type* funcType,
        ClassTypeDef* currentClass) {
    ReturnNode* returnNode = (ReturnNode*) expression;

    if(returnNode->returnValue == nullptr) {
        if(funcType != &typeVoid) {
            if(funcType == &typeError) {
                errorAt(&expression->token, "Cannot return outside of function");
            }
            else {
                errorAt(&expression->token, "Cannot return void in non-void function");
            }

            return &typeError;
        }
    }
    else {
        Type* returnType = typeCheckStatement(returnNode->returnValue, stringDeduplicator, varTypes,
                depth, funcSignatures, funcType, currentClass);
        
        if(returnType == &typeError) return returnType;
        
        if(!returnType->couldBeInstanceOf(funcType)) {
            if(funcType == &typeError) {
                errorAt(&expression->token, "Cannot return outside of function");
            }
            else {
                errorAt(&expression->token, "Cannot return value of different type from function");
            }

            return &typeError;
        }
    }

    return &typeVoid;
}

static Type* typeCheckUnary(ASTNode* expression, StringDeduplicator& stringDeduplicator,
        vector<VarType>& varTypes, uint8_t depth, vector<WolfCallable*>& funcSignatures, Type* funcType,
        ClassTypeDef* currentClass) {
    UnaryNode* unary = (UnaryNode*) expression;
    
    Type* insideType = typeCheckStatement(unary->inner, stringDeduplicator, varTypes, depth,
            funcSignatures, funcType, currentClass);
    if (insideType == &typeError) return insideType;

    switch(unary->token.type) {
        case TOKEN_BIT_NOT: {
            if(insideType == &typeFloat) {
                errorAt(&unary->token, "Unexpected type: No definition of ~ for type float.");
                return &typeError;
            }
        }
        case TOKEN_MINUS: {
            if(insideType == &typeChar) {
                Token fakeAs = Token();
                fakeAs.type = TOKEN_AS;
                fakeAs.line = unary->token.line;
                unary->inner = binaryNode(fakeAs, unary->inner, 
                        typeNode(&typeInt, fakeAs));
                unary->inner->returnType = &typeInt;
                
                unary->returnType = &typeInt;
                *expression = BinaryNode(fakeAs, &typeChar, unary->duplicate(), 
                        typeNode(&typeChar, fakeAs));
                
                return &typeChar;
            }
            
            if(insideType->isInstanceOf(&typeNumber) || insideType->couldBeInstanceOf(&typeNumber)) {
                return insideType;
            }
            
            char errorMessage[100];
            strcpy(errorMessage, "Unexpected type: No definition of ");
            strcat(errorMessage, unary->token.asString());
            strcat(errorMessage, " for type ");
            strcat(errorMessage, insideType->name);
            strcat(errorMessage, ".");
            errorAt(&unary->token, errorMessage);
            return &typeError;
        }
        case TOKEN_NOT: {
            if (insideType != &typeBool) {
                Token fakeAs = Token();
                fakeAs.type = TOKEN_AS;
                fakeAs.line = unary->inner->token.line;
                unary->inner = binaryNode(fakeAs, unary->inner, 
                        typeNode(&typeBool, fakeAs));
                unary->inner->returnType = &typeBool;
            }
            
            return &typeBool;
        }
        case TOKEN_PRINT: {
            if (insideType != &typeString) {
                Token fakeAs = Token();
                fakeAs.type = TOKEN_AS;
                fakeAs.line = unary->inner->token.line;
                printf("Type: %s\n", unary->inner->returnType->name);
                unary->inner = binaryNode(fakeAs, unary->inner, 
                        typeNode(&typeString, fakeAs));
                unary->inner->returnType = &typeString;
            }

            return &typeVoid;
        }
        case TOKEN_POP: {
            return &typeVoid;
        }
        case TOKEN_VAR_GET: {
            if(insideType->isInstanceOf(&typeConst)) {
                return insideType->typeParams[0];
            }

            return insideType;
        }
    }

    errorAt(&unary->token, "Unexpected unary expression. (Compiler malfunction!)");
    return &typeError;
}

static Type* typeCheckBinary(ASTNode* expression, StringDeduplicator& stringDeduplicator,
        vector<VarType>& varTypes, uint8_t depth, vector<WolfCallable*>& funcSignatures, Type* funcType,
        ClassTypeDef* currentClass) {
    BinaryNode* binary = (BinaryNode*) expression;
    Type* leftType = typeCheckStatement(binary->left, stringDeduplicator, varTypes, depth, funcSignatures,
            funcType, currentClass);
    Type* rightType = typeCheckStatement(binary->right, stringDeduplicator, varTypes, depth, funcSignatures,
            funcType, currentClass);
    
    if (leftType == &typeError) return leftType;
    if (rightType == &typeError) return rightType;

    switch(binary->token.type) {
        case TOKEN_PLUS: {
            if(leftType == &typeString && rightType == &typeString) {
                return &typeString;
            }
            if(leftType == &typeString) {
                if(rightType->couldBeInstanceOf(&typeString)) {
                    Token fakeAs = Token();
                    fakeAs.type = TOKEN_AS;
                    fakeAs.line = binary->left->token.line;
                    binary->left = binaryNode(fakeAs, binary->left, 
                            typeNode(rightType, fakeAs));
                    binary->left->returnType = rightType;
                    return rightType;
                }
                
                char errorMessage[80];
                strcpy(errorMessage, "Unexpected type: No definition of + for types string and ");
                strcat(errorMessage, rightType->name);
                strcat(errorMessage, ".");
                errorAt(&binary->token, errorMessage);
                return &typeError;
            }
            if(rightType == &typeString) {
                if(leftType->couldBeInstanceOf(&typeString)) {
                    Token fakeAs = Token();
                    fakeAs.type = TOKEN_AS;
                    fakeAs.line = binary->right->token.line;
                    binary->right = binaryNode(fakeAs, binary->right, 
                            typeNode(leftType, fakeAs));
                    binary->right->returnType = leftType;
                    return leftType;
                }
                
                char errorMessage[80];
                strcpy(errorMessage, "Unexpected type: No definition of + for types ");
                strcat(errorMessage, leftType->name);
                strcat(errorMessage, " and string.");
                errorAt(&binary->token, errorMessage);
                return &typeError;
            }
        }
        case TOKEN_MINUS:
        case TOKEN_STAR:
        case TOKEN_SLASH:
        case TOKEN_EXPONENT: {
            if(leftType == rightType && leftType == &typeChar) {
                Token fakeAs = Token();
                fakeAs.type = TOKEN_AS;
                fakeAs.line = binary->token.line;

                binary->left = binaryNode(fakeAs, binary->left, 
                        typeNode(&typeInt, fakeAs));
                binary->left->returnType = &typeInt;

                binary->right = binaryNode(fakeAs, binary->right, 
                        typeNode(&typeInt, fakeAs));
                binary->right->returnType = &typeInt;

                binary->returnType = &typeInt;
                *expression = BinaryNode(fakeAs, &typeChar, binary->duplicate(), 
                        typeNode(&typeChar, fakeAs));
                
                return &typeChar;
            }

            if(leftType == rightType && (leftType->isInstanceOf(&typeNumber) || leftType == &typeAny)) {
                return leftType;
            }

            if(leftType->couldBeInstanceOf(&typeNumber) && rightType->couldBeInstanceOf(&typeNumber)) {
                Type* returnType = getSurperiorNumberType(leftType, rightType);

                if(leftType != returnType) {
                    Token fakeAs = Token();
                    fakeAs.type = TOKEN_AS;
                    fakeAs.line = binary->left->token.line;
                    binary->left = binaryNode(fakeAs, binary->left, 
                            typeNode(returnType, fakeAs));
                    binary->left->returnType = returnType;
                }
                else {
                    Token fakeAs = Token();
                    fakeAs.type = TOKEN_AS;
                    fakeAs.line = binary->right->token.line;
                    binary->right = binaryNode(fakeAs, binary->right, 
                            typeNode(returnType, fakeAs));
                    binary->right->returnType = returnType;
                }

                return returnType;
            }

            char errorMessage[100];
            strcpy(errorMessage, "Unexpected type: No definition of ");
            strcat(errorMessage, binary->token.asString());
            strcat(errorMessage, " for types ");
            strcat(errorMessage, leftType->name);
            strcat(errorMessage, " and ");
            strcat(errorMessage, rightType->name);
            strcat(errorMessage, ".");
            errorAt(&binary->token, errorMessage);

            return &typeError;
        }
        case TOKEN_BIT_AND:
        case TOKEN_BIT_OR:
        case TOKEN_BIT_XOR:
        case TOKEN_LEFT_SHIFT:
        case TOKEN_RIGHT_SHIFT: {
            bool isShift = binary->token.type == TOKEN_LEFT_SHIFT || 
                    binary->token.type == TOKEN_RIGHT_SHIFT;
            
            if(leftType == rightType && leftType == &typeChar) {
                if(isShift) {
                    Token fakeAs = Token();
                    fakeAs.type = TOKEN_AS;
                    fakeAs.line = binary->token.line;

                    binary->left = binaryNode(fakeAs, binary->left, 
                            typeNode(&typeInt, fakeAs));
                    binary->left->returnType = &typeInt;

                    binary->right = binaryNode(fakeAs, binary->right, 
                            typeNode(&typeInt, fakeAs));
                    binary->right->returnType = &typeInt;

                    binary->returnType = &typeInt;
                    *expression = BinaryNode(fakeAs, &typeChar, binary->duplicate(), 
                        typeNode(&typeChar, fakeAs));
                }

                return &typeChar;
            }

            if(leftType == &typeFloat || rightType == &typeFloat) {
                char errorMessage[100];
                strcpy(errorMessage, "Unexpected type: No definition of ");
                strcat(errorMessage, binary->token.asString());
                strcat(errorMessage, " for types ");
                strcat(errorMessage, leftType->name);
                strcat(errorMessage, " and ");
                strcat(errorMessage, rightType->name);
                strcat(errorMessage, ".");
                errorAt(&binary->token, errorMessage);

                return &typeError;
            }

            if(leftType->couldBeInstanceOf(&typeNumber) && rightType->couldBeInstanceOf(&typeNumber)) {
                Type* returnType = getSurperiorNumberType(leftType, rightType);

                if(leftType != returnType) {
                    Token fakeAs = Token();
                    fakeAs.type = TOKEN_AS;
                    fakeAs.line = binary->left->token.line;
                    binary->left = binaryNode(fakeAs, binary->left, 
                            typeNode(returnType, fakeAs));
                    binary->left->returnType = returnType;
                }
                else {
                    Token fakeAs = Token();
                    fakeAs.type = TOKEN_AS;
                    fakeAs.line = binary->right->token.line;
                    binary->right = binaryNode(fakeAs, binary->right, 
                            typeNode(returnType, fakeAs));
                    binary->right->returnType = returnType;
                }

                return returnType;
            }

            char errorMessage[100];
            strcpy(errorMessage, "Unexpected type: No definition of ");
            strcat(errorMessage, binary->token.asString());
            strcat(errorMessage, " for types ");
            strcat(errorMessage, leftType->name);
            strcat(errorMessage, " and ");
            strcat(errorMessage, rightType->name);
            strcat(errorMessage, ".");
            errorAt(&binary->token, errorMessage);

            return &typeError;
        }
        case TOKEN_EQUAL_EQUAL:
        case TOKEN_NOT_EQUAL: {
            if(leftType == rightType) {
                if(leftType == &typeChar) {
                    Token fakeAs = Token();
                    fakeAs.type = TOKEN_AS;
                    fakeAs.line = binary->left->token.line;
                    binary->left = binaryNode(fakeAs, binary->left, 
                            typeNode(&typeInt, fakeAs));
                    binary->left->returnType = &typeInt;
                    
                    fakeAs.type = TOKEN_AS;
                    fakeAs.line = binary->right->token.line;
                    binary->right = binaryNode(fakeAs, binary->right, 
                            typeNode(&typeInt, fakeAs));
                    binary->right->returnType = &typeInt;
                }

                return &typeBool;
            }

            if(leftType->isInstanceOf(rightType)) {
                Token fakeAs = Token();
                fakeAs.type = TOKEN_AS;
                fakeAs.line = binary->left->token.line;
                binary->left = binaryNode(fakeAs, binary->left, 
                        typeNode(rightType, fakeAs));
                binary->left->returnType = rightType;
                return &typeBool;
            }

            if(rightType->isInstanceOf(leftType)) {
                Token fakeAs = Token();
                fakeAs.type = TOKEN_AS;
                fakeAs.line = binary->right->token.line;
                binary->right = binaryNode(fakeAs, binary->right, 
                        typeNode(leftType, fakeAs));
                binary->right->returnType = leftType;
                return &typeBool;
            }

            if(leftType->isInstanceOf(&typeNumber) && rightType->isInstanceOf(&typeNumber)) {
                Type* surperiorType = getSurperiorNumberType(leftType, rightType);

                if(leftType != surperiorType) {
                    Token fakeAs = Token();
                    fakeAs.type = TOKEN_AS;
                    fakeAs.line = binary->left->token.line;
                    binary->left = binaryNode(fakeAs, binary->left, 
                            typeNode(surperiorType, fakeAs));
                    binary->left->returnType = surperiorType;
                }
                else {
                    Token fakeAs = Token();
                    fakeAs.type = TOKEN_AS;
                    fakeAs.line = binary->right->token.line;
                    binary->right = binaryNode(fakeAs, binary->right, 
                            typeNode(surperiorType, fakeAs));
                    binary->right->returnType = surperiorType;
                }

                return &typeBool;
            }

            char errorMessage[100];
            strcpy(errorMessage, "Unexpected type: No definition of ");
            strcat(errorMessage, binary->token.asString());
            strcat(errorMessage, " for types ");
            strcat(errorMessage, leftType->name);
            strcat(errorMessage, " and ");
            strcat(errorMessage, rightType->name);
            strcat(errorMessage, ".");
            errorAt(&binary->token, errorMessage);

            return &typeError;
        }
        case TOKEN_LESS:
        case TOKEN_LESS_EQUAL:
        case TOKEN_GREATER:
        case TOKEN_GREATER_EQUAL: {
            if(!leftType->couldBeInstanceOf(&typeNumber) || !rightType->couldBeInstanceOf(&typeNumber)) {
                char errorMessage[80];
                strcpy(errorMessage, "Unexpected type: No definition of ");
                strcat(errorMessage, binary->token.asString());
                strcat(errorMessage, " for types ");
                strcat(errorMessage, leftType->name);
                strcat(errorMessage, " and ");
                strcat(errorMessage, rightType->name);
                strcat(errorMessage, ".");
                errorAt(&binary->token, errorMessage);

                return &typeError;
            }
            
            if(leftType == rightType) {
                if(leftType == &typeChar) {
                    Token fakeAs = Token();
                    fakeAs.type = TOKEN_AS;
                    fakeAs.line = binary->left->token.line;
                    binary->left = binaryNode(fakeAs, binary->left, 
                            typeNode(&typeInt, fakeAs));
                    binary->left->returnType = &typeInt;
                    
                    fakeAs.type = TOKEN_AS;
                    fakeAs.line = binary->right->token.line;
                    binary->right = binaryNode(fakeAs, binary->right, 
                            typeNode(&typeInt, fakeAs));
                    binary->right->returnType = &typeInt;
                }
                return &typeBool;
            }

            if(leftType->isInstanceOf(rightType)) {
                Token fakeAs = Token();
                fakeAs.type = TOKEN_AS;
                fakeAs.line = binary->left->token.line;
                binary->left = binaryNode(fakeAs, binary->left, 
                        typeNode(rightType, fakeAs));
                binary->left->returnType = rightType;
                return &typeBool;
            }

            if(rightType->isInstanceOf(leftType)) {
                Token fakeAs = Token();
                fakeAs.type = TOKEN_AS;
                fakeAs.line = binary->right->token.line;
                binary->right = binaryNode(fakeAs, binary->right, 
                        typeNode(leftType, fakeAs));
                binary->right->returnType = leftType;
                return &typeBool;
            }

            if(leftType->isInstanceOf(&typeNumber) && rightType->isInstanceOf(&typeNumber)) {
                Type* surperiorType = getSurperiorNumberType(leftType, rightType);

                if(leftType != surperiorType) {
                    Token fakeAs = Token();
                    fakeAs.type = TOKEN_AS;
                    fakeAs.line = binary->left->token.line;
                    binary->left = binaryNode(fakeAs, binary->left, 
                            typeNode(surperiorType, fakeAs));
                    binary->left->returnType = surperiorType;
                }
                else {
                    Token fakeAs = Token();
                    fakeAs.type = TOKEN_AS;
                    fakeAs.line = binary->right->token.line;
                    binary->right = binaryNode(fakeAs, binary->right, 
                            typeNode(surperiorType, fakeAs));
                    binary->right->returnType = surperiorType;
                }

                return &typeBool;
            }

            char errorMessage[80];
            strcpy(errorMessage, "Unexpected type: No definition of ");
            strcat(errorMessage, binary->token.asString());
            strcat(errorMessage, " for types ");
            strcat(errorMessage, leftType->name);
            strcat(errorMessage, " and ");
            strcat(errorMessage, rightType->name);
            strcat(errorMessage, ".");
            errorAt(&binary->token, errorMessage);

            return &typeError;
        }
        case TOKEN_XOR: {
            if (leftType != &typeBool) {
                Token fakeAs = Token();
                fakeAs.type = TOKEN_AS;
                fakeAs.line = binary->left->token.line;
                ASTNode* boolTypeNode = typeNode(&typeBool, fakeAs);
                binary->left = binaryNode(fakeAs, binary->left, boolTypeNode);
                binary->left->returnType = &typeBool;
            }
            if (rightType != &typeBool) {
                Token fakeAs = Token();
                fakeAs.type = TOKEN_AS;
                fakeAs.line = binary->right->token.line;
                ASTNode* boolTypeNode = typeNode(&typeBool, fakeAs);
                binary->right = binaryNode(fakeAs, binary->right, boolTypeNode);
                binary->right->returnType = &typeBool;
            }

            return &typeBool;
        }
        case TOKEN_AS: {
            if(!canConvertExplicit(getTypeTag(leftType), getTypeTag(rightType))) {
                char errorMessage[60];
                strcpy(errorMessage, "Cannot convert ");
                strcat(errorMessage, leftType->name);
                strcpy(errorMessage, " to ");
                strcat(errorMessage, rightType->name);
                strcpy(errorMessage, ".");

                errorAt(&binary->token, errorMessage);
                return &typeError;
            }

            return rightType;
        }
        case TOKEN_EQUAL: {
            if(leftType->isInstanceOf(&typeConst)) {
                errorAt(&binary->token, "Can't assign value to constant");
            }
            uint8_t leftTag = getTypeTag(leftType);
            uint8_t rightTag = getTypeTag(rightType);

            if(canConvertImplicit(rightTag, leftTag)) {
                if(rightTag != leftTag) {
                    Token fakeAs = Token();
                    fakeAs.type = TOKEN_AS;
                    fakeAs.line = binary->right->token.line;
                    binary->right = binaryNode(fakeAs, binary->right, 
                            typeNode(leftType, fakeAs));
                    binary->right->returnType = leftType;
                }

                return leftType;
            }
            else {
                char errorMessage[60];
                strcpy(errorMessage, "Cannot implicitly convert value of type ");
                strcat(errorMessage, rightType->name);
                strcat(errorMessage, " to type ");
                strcat(errorMessage, leftType->name);
                strcat(errorMessage, ".");
                errorAt(&binary->token, errorMessage);

                return &typeError;
            }
        }
    }

    errorAt(&binary->token, "Unexpected binary expression. (Compiler malfunction!)");
    return &typeError;
}

static Type* typeCheckAccess(ASTNode* expression, StringDeduplicator& stringDeduplicator,
        vector<VarType>& varTypes, uint8_t depth, vector<WolfCallable*>& funcSignatures, Type* funcType,
        ClassTypeDef* currentClass) {
    AccessNode* access = (AccessNode*) expression;
    Type* leftType = typeCheckStatement(access->left, stringDeduplicator, varTypes, depth,
            funcSignatures, funcType, currentClass);
    
    printf("%s\n", leftType->name);
    
    Value identifierString = createString(access->right->token.asString(), stringDeduplicator);

    Type* varType = nullptr;
    for(int i = 0; i < leftType->classDef->varNames.size(); i++) {
        if(leftType->classDef->varNames[i] == identifierString.object) {
            varType = leftType->classDef->varTypes[i];
        }
    }

    if(varType == nullptr) {
        for(int i = 0; i < leftType->classDef->functionDefinitions.size(); i++) {
            if(leftType->classDef->functionDefinitions[i]->name == identifierString.object) {
                printf("Size: %d\ni: %d\n", leftType->classDef->functionDefinitions.size(), i);
                varType = leftType->classDef->functionDefinitions[i]->type;
                break;
            }
        }

        printf("(Type check access) %s\n", varType->name);

        if(varType == nullptr) {
            errorAt(&access->right->token, "Could not find member with name");
        }
    }

    return varType;
}

static Type* typeCheckShortCircuit(ASTNode* expression, StringDeduplicator& stringDeduplicator,
        vector<VarType>& varTypes, uint8_t depth, vector<WolfCallable*>& funcSignatures, Type* funcType,
        ClassTypeDef* currentClass) {
    ShortCircuitNode* shortCircuit = (ShortCircuitNode*) expression;

    Type* leftType = typeCheckStatement(shortCircuit->left, stringDeduplicator, varTypes, depth,
            funcSignatures, funcType, currentClass);
    Type* rightType = typeCheckStatement(shortCircuit->right, stringDeduplicator, varTypes, depth,
            funcSignatures, funcType, currentClass);
    
    if (leftType == &typeError) return leftType;
    if (rightType == &typeError) return rightType;

    Type* returnType = leftType->lca(rightType);

    if(leftType != returnType) {
        Token fakeAs = Token();
        fakeAs.type = TOKEN_AS;
        fakeAs.line = shortCircuit->left->token.line;
        shortCircuit->left = binaryNode(fakeAs, shortCircuit->left, 
                typeNode(returnType, fakeAs));
        shortCircuit->left->returnType = returnType;
    }
    if(rightType != returnType) {
        Token fakeAs = Token();
        fakeAs.type = TOKEN_AS;
        fakeAs.line = shortCircuit->right->token.line;
        shortCircuit->right = binaryNode(fakeAs, shortCircuit->right, 
                typeNode(returnType, fakeAs));
        shortCircuit->right->returnType = returnType;
    }

    return returnType;
}

static Type* typeCheckCall(ASTNode* expression, StringDeduplicator& stringDeduplicator,
        vector<VarType>& varTypes, uint8_t depth, vector<WolfCallable*>& funcSignatures, Type* funcType,
        ClassTypeDef* currentClass) {
    CallNode* call = (CallNode*) expression;

    Type* callableType = typeCheckStatement(call->callable, stringDeduplicator, varTypes, depth, 
            funcSignatures, funcType, currentClass);

    if(!callableType->isInstanceOf(&typeCallable)) {
        errorAt(&call->token, "Unexpected type: Only callables can be called.");
        return &typeError;
    }

    vector<Type*> argTypes = {};

    for(int i = 0; i < call->args.size(); i++) {
        argTypes.push_back(typeCheckStatement(call->args[i], stringDeduplicator, varTypes, depth, 
                funcSignatures, funcType, currentClass));
    }

    if(argTypes.size() > callableType->typeParams.size() - 1) {
        errorAt(&call->token, "Too many parameters in function call");
        return &typeError;
    }
    else if(argTypes.size() < callableType->typeParams.size() - 1) {
        errorAt(&call->token, "Too few parameters in function call");
        return &typeError;
    }

    for(int i = 0; i < argTypes.size(); i++) {
        Type* argType = argTypes[i];
        Type* paramType = callableType->typeParams[i + 1];

        if(!canConvertImplicit(getTypeTag(argType), getTypeTag(paramType))) {
            char* errorMessage = new char[255]{'\0'};
            strcat(errorMessage, "Can't convert argument of type ");
            strcat(errorMessage, argType->name);
            strcat(errorMessage, " to ");
            strcat(errorMessage, paramType->name);

            errorAt(&call->args[i]->token, errorMessage);

            delete[] errorMessage;

            return &typeError;
        }
    }

    return callableType->typeParams[0];
}

static Type* typeCheckInitializer(ASTNode* expression, StringDeduplicator& stringDeduplicator,
        vector<VarType>& varTypes, uint8_t depth, vector<WolfCallable*>& funcSignatures, Type* funcType,
        ClassTypeDef* currentClass) {
    printf("Type checking initializer\n");

    InitializerNode* initializer = (InitializerNode*) expression;

    UnaryNode* classNodeUnary = (UnaryNode*) initializer->classNode;

    if(!typeExists(classNodeUnary->inner->token.asString())) {
        errorAt(&classNodeUnary->inner->token, "Expected type before initializer ('.new()')");
        return &typeError;
    }

    printf("Found class type: %s\n", typeCheckType(typeNode(classNodeUnary->inner->token, {}))->name);

    initializer->classNode = typeNode(classNodeUnary->inner->token, {});
    delete classNodeUnary->inner;
    delete classNodeUnary;

    Type* classType = typeCheckType(initializer->classNode);
    ClassTypeDef* classDef = classType->classDef;

    initializer->classNode->returnType = classType;

    if(classType->classDef == nullptr) {
        errorAt(&initializer->classNode->token, "Expected class type before .new");
        return &typeError;
    }

    vector<Type*> argTypes = {};

    for(int i = 0; i < initializer->args.size(); i++) {
        argTypes.push_back(typeCheckStatement(initializer->args[i], stringDeduplicator, varTypes, depth, 
                funcSignatures, funcType, currentClass));
    }

    vector<Type*> expectedArgTypes;

    if(classDef->initializer == nullptr) {
        expectedArgTypes = classDef->varTypes;
    }
    else {
        expectedArgTypes = classDef->initializer->paramTypes;
    }

    if(argTypes.size() > expectedArgTypes.size()) {
        errorAt(&initializer->token, "Too many parameters in class initializer");
        return &typeError;
    }
    else if(argTypes.size() < expectedArgTypes.size()) {
        errorAt(&initializer->token, "Too few parameters in class initializer");
        return &typeError;
    }

    for(int i = 0; i < argTypes.size(); i++) {
        Type* argType = argTypes[i];
        Type* expectedType = expectedArgTypes[i];

        if(!canConvertImplicit(getTypeTag(argType), getTypeTag(expectedType))) {
            char* errorMessage = new char[255]{'\0'};
            strcat(errorMessage, "Can't convert argument of type ");
            strcat(errorMessage, argType->name);
            strcat(errorMessage, " to ");
            strcat(errorMessage, expectedType->name);

            errorAt(&initializer->args[i]->token, errorMessage);

            delete[] errorMessage;

            return &typeError;
        }
    }

    return classType;
}

static Type* typeCheckVarDec(ASTNode* expression, StringDeduplicator& stringDeduplicator,
        vector<VarType>& varTypes, uint8_t depth, vector<WolfCallable*>& funcSignatures, Type* funcType,
        ClassTypeDef* currentClass, bool supressVarTypeEntry = false) {
    VarDecNode* varDec = (VarDecNode*) expression;

    Type* firstType = typeCheckStatement(varDec->typeNode, stringDeduplicator, varTypes, depth, 
            funcSignatures, funcType, currentClass);
    
    if(depth > 0 && !supressVarTypeEntry) {
        char* originalName = varDec->nameNode->token.asString();
        Value nameString = getString(originalName, stringDeduplicator);

        VarType varTypeEntry = {
            .nameString = nameString,
            .type = firstType,
            .depth = depth,
        };

        varTypes.push_back(varTypeEntry);
    }

    Type* secondType = typeCheckStatement(varDec->nameNode, stringDeduplicator, varTypes, depth,
            funcSignatures, funcType, currentClass);
    
    Type* thirdType;
    if(varDec->initializerNode == nullptr) {
        thirdType = firstType;
    }
    else {
        thirdType = typeCheckStatement(varDec->initializerNode, stringDeduplicator, varTypes, depth,
                funcSignatures, funcType, currentClass);
    }

    if (firstType == &typeError) return &typeError;
    if (secondType == &typeError) return &typeError;
    if (thirdType == &typeError) return &typeError;

    uint8_t thirdTag = getTypeTag(thirdType);
    uint8_t firstTag = getTypeTag(firstType);

    if(canConvertImplicit(thirdTag, firstTag)) {
        if(firstTag != thirdTag) {
            Token fakeAs = Token();
            fakeAs.type = TOKEN_AS;
            fakeAs.line = varDec->initializerNode->token.line;
            varDec->initializerNode = binaryNode(fakeAs, varDec->initializerNode, 
                    typeNode(thirdType, fakeAs));
            varDec->initializerNode->returnType = thirdType;
        }

        return firstType;
    }
    else {
        char errorMessage[80];
        strcpy(errorMessage, "Cannot implicitly convert value of type ");
        strcat(errorMessage, thirdType->name);
        strcat(errorMessage, " to type ");
        strcat(errorMessage, firstType->name);
        strcat(errorMessage, ".");
        errorAt(&varDec->token, errorMessage);

        return &typeError;
    }

    return &typeError;
}

static Type* typeCheckBlock(ASTNode* expression, StringDeduplicator& stringDeduplicator,
        vector<VarType>& varTypes, uint8_t depth, vector<WolfCallable*>& funcSignatures, Type* funcType,
        ClassTypeDef* currentClass) {
    depth++;

    BlockNode* block = (BlockNode*) expression;

    size_t statementCount = block->statements.size();

    for(size_t i = 0; i < statementCount; i++) {
        typeCheckStatement(block->statements[i], stringDeduplicator, varTypes, depth, funcSignatures,
                funcType, currentClass);
    }

    while(varTypes.back().depth == depth) {
        varTypes.pop_back();
    }

    return &typeVoid;
}

static Type* typeCheckFunc(ASTNode* expression, StringDeduplicator& stringDeduplicator,
        vector<VarType>& varTypes, uint8_t depth, vector<WolfCallable*>& funcSignatures,
        ClassTypeDef* currentClass) {
    FuncNode* func = (FuncNode*) expression;

    Value funcName;

    WolfCallable* funcSignature = nullptr;

    if(func->nameNode != nullptr) {
        funcName = getString(func->nameNode->token.asString(), stringDeduplicator);

        for(int i = 0; i < funcSignatures.size(); i++) {
            if(funcSignatures[i]->name == funcName.object) {
                funcSignature = funcSignatures[i];
                printf("%s\n", funcSignature->returnType->name);
                break;
            }
        }

        if(funcSignature == nullptr) {
            errorAt(&func->token, "Couldn't find func");
        }
    }
    else {
        funcName.object = nullptr;

        vector<Type*> paramTypes = {};

        for(int i = 0; i < func->paramTypeNodes.size(); i++) {
            paramTypes.push_back(typeCheckType(func->paramTypeNodes[i]));
        }

        funcSignature = new WolfCallable(
            typeCheckType(func->returnTypeNode),
            paramTypes,
            nullptr,
            new Chunk(),
            {},
            {},
            nullptr
        );

        compilerObjects.push_back(funcSignature);

        //Don't register this object because we delete it ourselves
    }

    depth = 1;

    vector<VarType> insideVarTypes = {};

    for(int i = 0; i < varTypes.size(); i++) {
        if(varTypes[i].depth == 0) {
            insideVarTypes.push_back(varTypes[i]);
        }
        else {
            if(!varTypes[i].type->isInstanceOf(&typeConst)) {
                VarType varType = varTypes[i];
                varType.type = createOrGetVariation(&typeConst, {varTypes[i].type});
                insideVarTypes.push_back(varType);
            }
            else {
                insideVarTypes.push_back(varTypes[i]);
            }
        }
    }

    for(int i = 0; i < func->paramTypeNodes.size(); i++) {
        char* nameString = func->paramNameNodes[i]->token.asString();

        Value nameValue = createString(nameString, stringDeduplicator);
        compilerObjects.push_back(nameValue.object);

        insideVarTypes.push_back({
            nameValue,
            typeCheckType(func->paramTypeNodes[i]),
            1
        });

        delete[] nameString;
    }

    typeCheckStatement(func->block, stringDeduplicator, insideVarTypes, depth, funcSignatures,
            funcSignature->returnType, currentClass);

    if(func->nameNode != nullptr) return &typeVoid;

    vector<Type*> typeParams = {};

    typeParams.push_back(funcSignature->returnType);

    for(int i = 0; i < funcSignature->paramTypes.size(); i++) {
        typeParams.push_back(funcSignature->paramTypes[i]);
    }

    delete funcSignature;

    return createOrGetVariation(&typeCallable, typeParams);
}

static Type* typeCheckIf(ASTNode* expression, StringDeduplicator& stringDeduplicator,
        vector<VarType>& varTypes, uint8_t depth, vector<WolfCallable*>& funcSignatures, Type* funcType,
        ClassTypeDef* currentClass) {
    IfNode* ifNode = (IfNode*) expression;

    Type* conditionType = typeCheckStatement(ifNode->condition, stringDeduplicator,
            varTypes, depth, funcSignatures, funcType, currentClass);
    Type* trueBlockType = typeCheckStatement(ifNode->trueBlock, stringDeduplicator,
            varTypes, depth, funcSignatures, funcType, currentClass);
    Type* falseBlockType = &typeVoid;

    if(ifNode->falseBlock != nullptr) {
        falseBlockType = typeCheckStatement(ifNode->falseBlock, stringDeduplicator,
            varTypes, depth, funcSignatures, funcType, currentClass);

        Type* returnType = trueBlockType->lca(falseBlockType);

        if(trueBlockType != returnType) {
            Token fakeAs = Token();
            fakeAs.type = TOKEN_AS;
            fakeAs.line = ifNode->trueBlock->token.line;
            ifNode->trueBlock = binaryNode(fakeAs, ifNode->trueBlock, 
                    typeNode(returnType, fakeAs));
            ifNode->trueBlock->returnType = returnType;
        }
        if(falseBlockType != returnType) {
            Token fakeAs = Token();
            fakeAs.type = TOKEN_AS;
            fakeAs.line = ifNode->falseBlock->token.line;
            ifNode->falseBlock = binaryNode(fakeAs, ifNode->falseBlock, 
                    typeNode(returnType, fakeAs));
            ifNode->falseBlock->returnType = returnType;
        }
    }
    
    if(conditionType != &typeBool) {
        Token fakeAs = Token();
        fakeAs.type = TOKEN_AS;
        fakeAs.line = ifNode->condition->token.line;
        ASTNode* boolTypeNode = typeNode(&typeBool, fakeAs);
        ifNode->condition = binaryNode(fakeAs, ifNode->condition, boolTypeNode);
        ifNode->condition->returnType = &typeBool;
    }

    return trueBlockType->lca(falseBlockType);
}

static Type* typeCheckWhile(ASTNode* expression, StringDeduplicator& stringDeduplicator,
        vector<VarType>& varTypes, uint8_t depth, vector<WolfCallable*>& funcSignatures, Type* funcType,
        ClassTypeDef* currentClass) {
    WhileNode* whileNode = (WhileNode*) expression;

    Type* conditionType = typeCheckStatement(whileNode->condition, stringDeduplicator,
            varTypes, depth, funcSignatures, funcType, currentClass);
    Type* blockType = typeCheckStatement(whileNode->block, stringDeduplicator,
            varTypes, depth, funcSignatures, funcType, currentClass);
    
    if(conditionType != &typeBool) {
        Token fakeAs = Token();
        fakeAs.type = TOKEN_AS;
        fakeAs.line = whileNode->condition->token.line;
        ASTNode* boolTypeNode = typeNode(&typeBool, fakeAs);
        whileNode->condition = binaryNode(fakeAs, whileNode->condition, boolTypeNode);
        whileNode->condition->returnType = &typeBool;
    }

    return &typeVoid;
}

static Type* typeCheckForInRange(ASTNode* expression, StringDeduplicator& stringDeduplicator,
        vector<VarType>& varTypes, uint8_t depth, vector<WolfCallable*>& funcSignatures, Type* funcType,
        ClassTypeDef* currentClass) {
    depth++;

    ForInRangeNode* forInRange = (ForInRangeNode*) expression;

    Type* varType = typeCheckStatement(forInRange->varType, stringDeduplicator, varTypes, depth,
            funcSignatures, funcType, currentClass);
    if(!varType->isInstanceOf(&typeNumber)) {
        errorAt(&forInRange->varType->token, "For in range loop variable must have numeric type");
        return &typeError;
    }

    char* originalName = forInRange->varName->token.asString();
    Value nameString = getString(originalName, stringDeduplicator);
    VarType varTypeEntry = {
        .nameString = nameString,
        .type = varType,
        .depth = depth,
    };
    varTypes.push_back(varTypeEntry);

    typeCheckStatement(forInRange->varName, stringDeduplicator, varTypes, depth, funcSignatures, funcType,
            currentClass);

    int rangeArgCount = forInRange->rangeArgs.size();

    for(int i = 0; i < rangeArgCount; i++) {
        ASTNode* rangeArg = forInRange->rangeArgs[i];
        Type* rangeArgType = typeCheckStatement(rangeArg, stringDeduplicator, varTypes, depth,
                funcSignatures, funcType, currentClass);

        if(rangeArgType != varType) {
            Token fakeAs = forInRange->token;
            fakeAs.type = TOKEN_AS;
            forInRange->rangeArgs[i] = binaryNode(fakeAs, rangeArg, forInRange->varType->duplicate());
        }
    }

    Type* returnType = typeCheckStatement(forInRange->block, stringDeduplicator, varTypes, depth,
            funcSignatures, funcType, currentClass);

    varTypes.pop_back();

    return returnType;
}

static Type* typeCheckClassOrStruct(ASTNode* expression, StringDeduplicator& stringDeduplicator,
        vector<VarType>& varTypes, uint8_t depth, vector<WolfCallable*>& funcSignatures, Type* funcType) {
    ClassOrStructNode* classOrStruct = (ClassOrStructNode*) expression;

    Type* type = classOrStruct->returnType;
    ClassTypeDef* classTypeDef = type->classDef;

    depth++;

    for(int i = 0; i < classOrStruct->members.size(); i++) {
        ASTNode* member = classOrStruct->members[i];

        if(member->nodeType == AST_FUNC) {
            printf("Dealing with func member\n");

            FuncNode* func = (FuncNode*) member;

            Value funcName = getString(func->nameNode->token.asString(), stringDeduplicator);

            printf("Name: %s\n", getString(funcName));

            WolfCallable* funcSignature = nullptr;

            for(int i = 0; i < classTypeDef->functionDefinitions.size(); i++) {
                printf("Checking against %s\n",
                        getString(Value(classTypeDef->functionDefinitions[i]->name)));
                
                if(classTypeDef->functionDefinitions[i]->name == funcName.object) {
                    printf("Found func signature\n");
                    funcSignature = classTypeDef->functionDefinitions[i];
                    break;
                }
            }

            if(funcName.object == getString("init", stringDeduplicator).object) {
                funcSignature = classTypeDef->initializer;
            }

            if(funcSignature == nullptr) {
                printf("FAILED TO FIND FUNC SIGNATURE! THIS SHOULDN'T HAVE HAPPENED");
                return &typeError;
            }

            funcSignatures.push_back(funcSignature);
        }
    }

    if(classTypeDef->initializer != nullptr) {
        funcSignatures.push_back(classTypeDef->initializer);
    }

    for(int i = 0; i < classOrStruct->members.size(); i++) {
        ASTNode* member = classOrStruct->members[i];

        if(member->nodeType == AST_VAR_DEC) {
            VarDecNode* varDec = (VarDecNode*) member;
            typeCheckVarDec(varDec, stringDeduplicator, varTypes, depth, funcSignatures, funcType,
                    classTypeDef, true);
        }
        else {
            FuncNode* func = (FuncNode*) member;
            typeCheckFunc(func, stringDeduplicator, varTypes, depth, funcSignatures, classTypeDef);
        }
    }

    for(int i = classTypeDef->functionDefinitions.size() - 1; i >= 0; i--) {
        funcSignatures.pop_back();
    }

    return type;
}

static Type* typeCheckStatement(ASTNode* expression, StringDeduplicator& stringDeduplicator,
        vector<VarType>& varTypes, uint8_t depth, vector<WolfCallable*>& funcSignatures, Type* funcType,
        ClassTypeDef* currentClass) {
    expression->print();
    printf("\n");

    printf("Expression type: %d\n", expression->nodeType);

    switch(expression->nodeType) {
        case AST_LITERAL: {
            expression->returnType = typeCheckLiteral(expression);
            return expression->returnType;
        }
        case AST_IDENTIFIER: {
            expression->returnType = typeCheckIdentifier(expression, stringDeduplicator,
                    varTypes, funcSignatures, currentClass);
            return expression->returnType;
        }
        case AST_TYPE: {
            expression->returnType = typeCheckType(expression);
            return expression->returnType;
        }
        case AST_STATEMENT_TOKEN: {
            expression->returnType = typeCheckStatementToken(expression, funcType);
            return expression->returnType;
        }
        case AST_RETURN: {
            expression->returnType = typeCheckReturn(expression, stringDeduplicator,
                    varTypes, depth, funcSignatures, funcType, currentClass);
            return expression->returnType;
        }
        case AST_UNARY: {
            expression->returnType = typeCheckUnary(expression, stringDeduplicator,
                    varTypes, depth, funcSignatures, funcType, currentClass);
            return expression->returnType;
        }
        case AST_BINARY: {
            expression->returnType = typeCheckBinary(expression, stringDeduplicator,
                    varTypes, depth, funcSignatures, funcType, currentClass);
            return expression->returnType;
        }
        case AST_ACCESS: {
            expression->returnType = typeCheckAccess(expression, stringDeduplicator,
                    varTypes, depth, funcSignatures, funcType, currentClass);
            return expression->returnType;
        }
        case AST_SHORT_CIRCUIT: {
            expression->returnType = typeCheckShortCircuit(expression, stringDeduplicator,
                    varTypes, depth, funcSignatures, funcType, currentClass);
            return expression->returnType;
        }
        case AST_CALL: {
            expression->returnType = typeCheckCall(expression, stringDeduplicator,
                    varTypes, depth, funcSignatures, funcType, currentClass);
            return expression->returnType;
        }
        case AST_INITIALIZER: {
            expression->returnType = typeCheckInitializer(expression, stringDeduplicator,
                    varTypes, depth, funcSignatures, funcType, currentClass);
            return expression->returnType;
        }
        case AST_VAR_DEC: {
            expression->returnType = typeCheckVarDec(expression, stringDeduplicator,
                    varTypes, depth, funcSignatures, funcType, currentClass);
            return expression->returnType;
        }
        case AST_BLOCK: {
            expression->returnType = typeCheckBlock(expression, stringDeduplicator,
                    varTypes, depth, funcSignatures, funcType, currentClass);
            return expression->returnType;
        }
        case AST_FUNC: {
            expression->returnType = typeCheckFunc(expression, stringDeduplicator,
                    varTypes, depth, funcSignatures, currentClass);
            return expression->returnType;
        }
        case AST_IF: {
            expression->returnType = typeCheckIf(expression, stringDeduplicator,
                    varTypes, depth, funcSignatures, funcType, currentClass);
            return expression->returnType;
        }
        case AST_WHILE: {
            expression->returnType = typeCheckWhile(expression, stringDeduplicator,
                    varTypes, depth, funcSignatures, funcType, currentClass);
            return expression->returnType;
        }
        case AST_FOR_IN_RANGE: {
            expression->returnType = typeCheckForInRange(expression, stringDeduplicator,
                    varTypes, depth, funcSignatures, funcType, currentClass);
            return expression->returnType;
        }
        case AST_CLASS_OR_STRUCT: {
            expression->returnType = typeCheckClassOrStruct(expression, stringDeduplicator,
                    varTypes, depth, funcSignatures, funcType);
            return expression->returnType;
        }
    }

    errorAt(&expression->token, "Unexpected expression. (Compiler malfunction!)");
    return &typeError;
}

static void compileStatement(ASTNode* expression, bool destructive, StringDeduplicator& stringDeduplicator,
        vector<VarType>& varTypes, uint8_t depth, uint32_t innerLoopStart, uint8_t innerLoopDepth,
        vector<uint32_t>& breakAddresses, vector<WolfCallable*>& funcSignatures, WolfCallable* currentFunc,
        ClassTypeDef* classDef);

static void compileLiteral(ASTNode* expression, StringDeduplicator& stringDeduplicator,
        vector<VarType>& varTypes, uint8_t depth) {
    switch(expression->token.type) {
        case TOKEN_TRUE: {
            emitConstant(newBoolValue(true), expression->token.line, false);
            break;
        }
        case TOKEN_FALSE: {
            emitConstant(newBoolValue(false), expression->token.line, false);
            break;
        }
        case TOKEN_STRING: {
            Value stringValue = createString(expression->token.start, stringDeduplicator);
            compilerObjects.push_back(stringValue.object);
            emitConstant(stringValue, expression->token.line, true);
            delete[] expression->token.start;
            break;
        }
        case TOKEN_NUMBER: {
            if(expression->token.start == nullptr) {
                if(expression->token.length == 0) {
                    emitConstant(newIntValue(0), expression->token.line, false);
                }
                else if(expression->token.length == 1) {
                    emitConstant(newFloatValue(0.0f), expression->token.line, false);
                }
                else if(expression->token.length == 2) {
                    emitConstant(newIntValue(1), expression->token.line, false);
                }
                else if(expression->token.length == 3) {
                    emitConstant(newFloatValue(1.0f), expression->token.line, false);
                }
                return;
            }

            char* string = expression->token.asString();
            emitConstant(newNumberValue(string), expression->token.line, false);
            delete[] string;
            break;
        }
    }
}

static void compileIdentifier(ASTNode* expression, StringDeduplicator& stringDeduplicator,
        vector<VarType>& varTypes, vector<WolfCallable*>& funcSignatures, WolfCallable* currentFunc,
        ClassTypeDef* classDef) {
    if(expression->token.line == 303) {
        printf("hi\n");
    }

    Value nameString = getString(expression->token.asString(), stringDeduplicator);
    
    uint8_t varDepth;
    int64_t varStackPosition = -1;

    if(classDef != nullptr) {
        int64_t classSlot = currentFunc->paramTypes.size() * 3;

        if(nameString.object == getString("self", stringDeduplicator).object) {
            emitConstant(newIntValue(classSlot), expression->token.line, false);
            emitByte(OP_ADD_FUNC_STACK_OFFSET, expression->token.line);
            return;
        }

        for(int i = varTypes.size() - 1; i >= 0; i--) {
            if(varTypes[i].depth == 0) {
                break;
            }

            if(varTypes[i].nameString.object == nameString.object) {
                varDepth = varTypes[i].depth;
                varStackPosition = i * 3 + 2;
                break;
            }
        }

        for(int i = classDef->varNames.size() - 1; i >= 0; i--) {
            if(classDef->varNames[i] == nameString.object) {
                emitConstant(newIntValue(classSlot), expression->token.line, false);
                emitByte(OP_ADD_FUNC_STACK_OFFSET, expression->token.line);
                emitByte(OP_GET_OBJECT, expression->token.line);
                emitConstant(newIntValue(i), expression->token.line, false);
                return;
            }
        }
        
        for(int i = classDef->functionDefinitions.size() - 1; i >= 0; i--) {
            if(classDef->functionDefinitions[i]->name == nameString.object) {
                emitConstant(Value(classDef->functionDefinitions[i]), expression->token.line, true);
                return;
            }
        }
    }

    for(int i = varTypes.size() - 1; i >= 0; i--) {
        if(varTypes[i].nameString.object == nameString.object) {
            varDepth = varTypes[i].depth;
            varStackPosition = i * 3 + 2;
            break;
        }
    }

    if(varStackPosition == -1) {
        for(int i = funcSignatures.size() - 1; i >= 0; i--) {
            if(funcSignatures[i]->name == nameString.object) {
                emitConstant(Value(funcSignatures[i]), expression->token.line, true);
                return;
            }
        }
        
        for(int i = nativeCallables.size() - 1; i >= 0; i--) {
            if(nativeCallables[i].name == nameString.object) {
                emitConstant(Value(&nativeCallables[i]), expression->token.line, true);
                return;
            }
        }

        errorAt(&expression->token, "No matching identifier found");
    }

    if(currentFunc != nullptr && varDepth > 0) {
        for(int i = 0; i < varTypes.size(); i++) {
            if(varTypes[i].depth == 0) {
                varStackPosition -= 3;
            }
            else {
                break;
            }
        }
    }

    emitConstant(newIntValue(varStackPosition), expression->token.line, false);

    if(currentFunc != nullptr && varDepth > 0) {
        emitByte(OP_ADD_FUNC_STACK_OFFSET, expression->token.line);
    }
}

static void compileStatementToken(ASTNode* expression, StringDeduplicator& stringDeduplicator,
        vector<VarType>& varTypes, uint8_t depth, uint32_t innerLoopStart, uint8_t innerLoopDepth,
        vector<uint32_t>& breakAddresses) {
    switch(expression->token.type) {
        case TOKEN_CONTINUE: {
            if(innerLoopStart == 0 && innerLoopDepth == 255) {
                errorAt(&expression->token, "Cannot continue outside of loop");
            }

            vector<uint8_t> innerLoopStartBytes = getIntBytes(innerLoopStart, 4);
            for(uint8_t i = depth; i >= innerLoopDepth; i--) {
                emitByte(OP_END_BLOCK, expression->token.line);
                emitByte(i, expression->token.line);
            }

            emitByte(OP_GOTO_NO_COND, expression->token.line);
            emitByte(innerLoopStartBytes[0], expression->token.line);
            emitByte(innerLoopStartBytes[1], expression->token.line);
            emitByte(innerLoopStartBytes[2], expression->token.line);
            emitByte(innerLoopStartBytes[3], expression->token.line);
            break;
        }
        case TOKEN_BREAK: {
            if(innerLoopStart == 0 && innerLoopDepth == 255) {
                errorAt(&expression->token, "Cannot break outside of loop");
            }

            vector<uint8_t> innerLoopStartBytes = getIntBytes(innerLoopStart, 4);
            for(uint8_t i = depth; i >= innerLoopDepth; i--) {
                emitByte(OP_END_BLOCK, expression->token.line);
                emitByte(i, expression->token.line);
            }

            emitByte(OP_GOTO_NO_COND, expression->token.line);
            breakAddresses.push_back(currentChunk->code.size());
            emitByte(0, expression->token.line);
            emitByte(0, expression->token.line);
            emitByte(0, expression->token.line);
            emitByte(0, expression->token.line);
            break;
        }
    }
}

static void compileReturn(ASTNode* expression, bool destructive, StringDeduplicator& stringDeduplicator,
        vector<VarType>& varTypes, uint8_t depth, uint32_t innerLoopStart, uint8_t innerLoopDepth,
        vector<uint32_t>& breakAddresses, vector<WolfCallable*>& funcSignatures, WolfCallable* currentFunc,
        ClassTypeDef* classDef) {
    ReturnNode* returnNode = (ReturnNode*) expression;

    if(returnNode->returnValue != nullptr) {
        compileStatement(returnNode->returnValue, destructive, stringDeduplicator, varTypes, depth,
                innerLoopStart, innerLoopDepth, breakAddresses, funcSignatures, currentFunc, classDef);
        emitByte(OP_RETURN_VALUE, expression->token.line);
    }
    else {
        emitByte(OP_RETURN, expression->token.line);
    }

    emitByte(depth, expression->token.line);
    emitByte(classDef == nullptr ? 0 : 255, expression->token.line);
}

static void compileUnary(ASTNode* expression, bool destructive, StringDeduplicator& stringDeduplicator,
        vector<VarType>& varTypes, uint8_t depth, uint32_t innerLoopStart, uint8_t innerLoopDepth,
        vector<uint32_t>& breakAddresses, vector<WolfCallable*>& funcSignatures, WolfCallable* currentFunc,
        ClassTypeDef* classDef) {
    UnaryNode* unary = (UnaryNode*) expression;

    ASTNodeType innerNodeType = unary->inner->nodeType;
    Type* innerType = unary->inner->returnType;
    Token innerToken = unary->inner->token;
    
    bool earlyExit = false;
    if(unary->token.type == TOKEN_VAR_GET) {
        if(unary->inner->returnType->isInstanceOf(&typeCallable)) {
            if(unary->inner->nodeType == AST_ACCESS) {
                earlyExit = true;
            }
            else if(unary->inner->nodeType == AST_IDENTIFIER) {
                if(matchesFuncSignature(unary->inner->token, funcSignatures, stringDeduplicator,
                        classDef)) {
                    earlyExit = true;
                }
            }
        }
    }

    compileStatement(unary->inner, destructive, stringDeduplicator, varTypes, depth, innerLoopStart,
            innerLoopDepth, breakAddresses, funcSignatures, currentFunc, classDef);
    
    if(earlyExit) {
        return;
    }

    switch(unary->token.type) {
        case TOKEN_MINUS: {
            if(innerType == &typeInt) emitByte(OP_NEGATE_INT, unary->token.line);
            else if(innerType == &typeFloat) emitByte(OP_NEGATE_FLOAT, unary->token.line);
            else if(innerType == &typeNumber || innerType == &typeAny) {
                emitByte(OP_NEGATE_TAGGED, unary->token.line);
            }
            return;
        }
        case TOKEN_BIT_NOT: {
            if(innerType == &typeInt) emitByte(OP_NOT_INT, unary->token.line);
            else if(innerType == &typeNumber || innerType == &typeAny) {
                emitByte(OP_BIT_NOT_TAGGED, unary->token.line);
            }
            return;
        }
        case TOKEN_NOT: {
            emitByte(OP_NOT_INT, unary->token.line);
            return;
        }
        case TOKEN_PRINT: {
            emitByte(OP_PRINT, unary->token.line);
            return;
        }
        case TOKEN_POP: {
            if(innerType == &typeVoid) {
                return;
            }
            
            emitByte(OP_POP, unary->token.line);
            return;
        }
        case TOKEN_VAR_GET: {
            if(innerType->isInstanceOf(&typeConst)) {
                innerType = innerType->typeParams[0];
            }
            
            if(innerNodeType == AST_ACCESS) {
                emitByte(OP_GET_MEMBER, unary->token.line);
            }
            else {
                Value nameString = createString(innerToken.asString(), stringDeduplicator);

                if(classDef != nullptr) {
                    if(nameString.object == getString("self", stringDeduplicator).object) {
                        emitByte(OP_GET_OBJECT, unary->token.line);
                        return;
                    }

                    for(int i = classDef->varNames.size() - 1; i >= 0; i--) {
                        if(classDef->varNames[i] == nameString.object) {
                            emitByte(OP_GET_MEMBER, unary->token.line);
                            return;
                        }
                    }
                }

                if(innerType->inPlace) {
                    emitByte(OP_GET_IN_PLACE, unary->token.line);
                }
                else {
                    emitByte(OP_GET_OBJECT, unary->token.line);
                }
            }
            
            return;
        }
    }
}

static void compileBinary(ASTNode* expression, bool destructive, StringDeduplicator& stringDeduplicator,
        vector<VarType>& varTypes, uint8_t depth, uint32_t innerLoopStart, uint8_t innerLoopDepth,
        vector<uint32_t>& breakAddresses, vector<WolfCallable*>& funcSignatures, WolfCallable* currentFunc,
        ClassTypeDef* classDef) {
    BinaryNode* binary = (BinaryNode*) expression;

    Type* returnType = binary->returnType;
    Type* leftType = binary->left->returnType;
    ASTNodeType leftNodeType = binary->left->nodeType;
    Token leftToken = binary->left->token;
    int line = binary->token.line;
    
    compileStatement(binary->left, destructive, stringDeduplicator, varTypes, depth, innerLoopStart, innerLoopDepth,
            breakAddresses, funcSignatures, currentFunc, classDef);
    compileStatement(binary->right, destructive, stringDeduplicator, varTypes, depth, innerLoopStart, innerLoopDepth,
            breakAddresses, funcSignatures, currentFunc, classDef);

    switch(binary->token.type) {
        case TOKEN_BIT_AND: {
            if(returnType == &typeInt) emitByte(OP_AND_INT, line);
            else if(returnType == &typeNumber || returnType == &typeAny) {
                emitByte(OP_AND_TAGGED, line);
            }
            return;
        }
        case TOKEN_BIT_OR: {
            if(returnType == &typeInt) emitByte(OP_OR_INT, line);
            else if(returnType == &typeNumber || returnType == &typeAny) {
                emitByte(OP_OR_TAGGED, line);
            }
            return;
        }
        case TOKEN_BIT_XOR: {
            if(returnType == &typeInt) emitByte(OP_XOR_INT, line);
            else if(returnType == &typeNumber || returnType == &typeAny) {
                emitByte(OP_XOR_TAGGED, line);
            }
            return;
        }
        case TOKEN_LEFT_SHIFT: {
            if(returnType == &typeInt) emitByte(OP_LEFT_SHIFT_INT, line);
            else if(returnType == &typeNumber || returnType == &typeAny) {
                emitByte(OP_LEFT_SHIFT_TAGGED, line);
            }
            return;
        }
        case TOKEN_RIGHT_SHIFT: {
            if(returnType == &typeInt) emitByte(OP_RIGHT_SHIFT_INT, line);
            else if(returnType == &typeNumber || returnType == &typeAny) {
                emitByte(OP_RIGHT_SHIFT_TAGGED, line);
            }
            return;
        }
        case TOKEN_PLUS: {
            if(returnType == &typeInt) emitByte(OP_ADD_INT, line);
            else if(returnType == &typeFloat) emitByte(OP_ADD_FLOAT, line);
            else if(returnType == &typeString) emitByte(OP_CONCATENATE, line);
            else if(returnType == &typeNumber || returnType == &typeAny) {
                emitByte(OP_ADD_TAGGED, line);
            }
            return;
        }
        case TOKEN_MINUS: {
            if(returnType == &typeInt) {
                emitByte(OP_NEGATE_INT, line);
                emitByte(OP_ADD_INT, line);
            }
            else if(returnType == &typeFloat) {
                emitByte(OP_NEGATE_FLOAT, line);
                emitByte(OP_ADD_FLOAT, line);
            }
            else if(returnType == &typeNumber || returnType == &typeAny) {
                emitByte(OP_SUBTRACT_TAGGED, line);
            }
            return;
        }
        case TOKEN_STAR: {
            if(returnType == &typeInt) emitByte(OP_MULTIPLY_INT, line);
            else if(returnType == &typeFloat) emitByte(OP_MULTIPLY_FLOAT, line);
            else if(returnType == &typeNumber || returnType == &typeAny) {
                emitByte(OP_MULTIPLY_TAGGED, line);
            }
            return;
        }
        case TOKEN_SLASH: {
            if(returnType == &typeInt) emitByte(OP_DIVIDE_INT, line);
            else if(returnType == &typeFloat) emitByte(OP_DIVIDE_FLOAT, line);
            else if(returnType == &typeNumber || returnType == &typeAny) {
                emitByte(OP_DIVIDE_TAGGED, line);
            }
            return;
        }
        case TOKEN_EXPONENT: {
            if(returnType == &typeInt) emitByte(OP_EXPONENTIATE_INT, line);
            else if(returnType == &typeFloat) emitByte(OP_EXPONENTIATE_FLOAT, line);
            else if(returnType == &typeNumber || returnType == &typeAny) {
                emitByte(OP_EXPONENTIATE_TAGGED, line);
            }
            return;
        }
        case TOKEN_EQUAL_EQUAL: {
            if(leftType == &typeInt) emitByte(OP_EQUAL_INT, line);
            else if(leftType == &typeFloat) emitByte(OP_EQUAL_FLOAT, line);
            else if(leftType == &typeString) emitByte(OP_EQUAL_STRING, line);
            else if(leftType == &typeNumber || leftType == &typeAny) emitByte(OP_EQUAL_TAGGED, line);
            return;
        }
        case TOKEN_NOT_EQUAL: {
            if(leftType == &typeInt) {
                emitByte(OP_EQUAL_INT, line);
                emitByte(OP_NOT_INT, line);
            }
            else if(leftType == &typeFloat) {
                emitByte(OP_EQUAL_FLOAT, line);
                emitByte(OP_NOT_INT, line);
            }
            else if(leftType == &typeString) {
                emitByte(OP_EQUAL_STRING, line);
                emitByte(OP_NOT_INT, line);
            }
            else if(leftType == &typeNumber || leftType == &typeAny) {
                emitByte(OP_EQUAL_TAGGED, line);
                emitByte(OP_NOT_INT, line);
            }
            return;
        }
        case TOKEN_LESS: {
            if(leftType == &typeInt) emitByte(OP_LESS_INT, line);
            else if(leftType == &typeFloat) emitByte(OP_LESS_FLOAT, line);
            else if(leftType == &typeNumber || leftType == &typeAny) emitByte(OP_LESS_TAGGED, line);
            return;
        }
        case TOKEN_GREATER: {
            if(leftType == &typeInt) emitByte(OP_GREATER_INT, line);
            else if(leftType == &typeFloat) emitByte(OP_GREATER_FLOAT, line);
            else if(leftType == &typeNumber || leftType == &typeAny) emitByte(OP_GREATER_TAGGED, line);
            return;
        }
        case TOKEN_LESS_EQUAL: {
            if(leftType == &typeInt) {
                emitByte(OP_GREATER_INT, line);
                emitByte(OP_NOT_INT, line);
            }
            else if(leftType == &typeFloat) {
                emitByte(OP_GREATER_FLOAT, line);
                emitByte(OP_NOT_INT, line);
            }
            else if(leftType == &typeNumber || leftType == &typeAny) {
                emitByte(OP_GREATER_TAGGED, line);
                emitByte(OP_NOT_INT, line);
            }
            return;
        }
        case TOKEN_GREATER_EQUAL: {
            if(leftType == &typeInt) {
                emitByte(OP_LESS_INT, line);
                emitByte(OP_NOT_INT, line);
            }
            else if(leftType == &typeFloat) {
                emitByte(OP_LESS_FLOAT, line);
                emitByte(OP_NOT_INT, line);
            }
            else if(leftType == &typeNumber || leftType == &typeAny) {
                emitByte(OP_LESS_TAGGED, line);
                emitByte(OP_NOT_INT, line);
            }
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
            
            if(returnType == &typeAny || returnType == &typeNumber) {
                if(leftType == &typeAny || leftType == &typeNumber) {
                    return;
                }

                Type* tagType = leftType;

                if(returnType == &typeNumber && !leftType->isInstanceOf(&typeNumber)) {
                    if(leftType == &typeBool) {
                        emitByte(OP_CONVERT_STATIC, line);
                        emitByte(getTypeTag(&typeBool), line);
                        emitByte(getTypeTag(&typeChar), line);
                        tagType = &typeChar;
                    }
                    else {
                        char* errorMessage = new char[29 + strlen(leftType->name)];
                        strcpy(errorMessage, "Cannot convert ");
                        strcat(errorMessage, leftType->name);
                        strcpy(errorMessage, " to number.");

                        errorAt(&binary->token, errorMessage);
                        delete[] errorMessage;
                        return;
                    }
                }
                emitByte(OP_TAG, line);
                emitByte(getTypeTag(tagType), line);
                return;
            }
            else if(leftType == &typeAny || leftType == &typeNumber) {
                emitByte(OP_DETAG_AS, line);
                emitByte(getTypeTag(returnType), line);
                return;
            }
            else {
                emitByte(OP_CONVERT_STATIC, line);
                printf("Left type: %s (%d)", leftType->name, getTypeTag(leftType));
                emitByte(getTypeTag(leftType), line);
                emitByte(getTypeTag(returnType), line);
                return;
            }
            return;
        }
        case TOKEN_EQUAL: {
            if(leftNodeType == AST_ACCESS) {
                emitByte(OP_SET_MEMBER, line);
            }
            else {
                Value nameString = createString(leftToken.asString(), stringDeduplicator);

                if(classDef != nullptr) {
                    for(int i = classDef->varNames.size() - 1; i >= 0; i--) {
                        if(classDef->varNames[i] == nameString.object) {
                            emitByte(OP_SET_MEMBER, line);
                            return;
                        }
                    }
                }

                emitByte(OP_SET, line);
            }
            return;
        }
    }
}

static void compileAccess(ASTNode* expression, bool destructive, StringDeduplicator& stringDeduplicator,
        vector<VarType>& varTypes, uint8_t depth, uint32_t innerLoopStart, uint8_t innerLoopDepth,
        vector<uint32_t>& breakAddresses, vector<WolfCallable*>& funcSignatures, WolfCallable* currentFunc,
        ClassTypeDef* classDef) {
    AccessNode* access = (AccessNode*) expression;
    Type* classType = access->left->returnType;
    
    Value identifierString = createString(access->right->token.asString(), stringDeduplicator);
    
    delete access->right;
    
    bool foundMatch = false;
    for(int64_t i = 0; i < classType->classDef->varNames.size(); i++) {
        if(classType->classDef->varNames[i] == identifierString.object) {
            compileStatement(access->left, destructive, stringDeduplicator, varTypes, depth, innerLoopStart,
                    innerLoopDepth, breakAddresses, funcSignatures, currentFunc, classDef);
            emitConstant(Value(i), access->token.line, false);
            foundMatch = true;
        }
    }

    if(!foundMatch) {
        delete access->left;

        for(int64_t i = 0; i < classType->classDef->functionDefinitions.size(); i++) {
            if(classType->classDef->functionDefinitions[i]->name == identifierString.object) {
                emitConstant(classType->classDef->functionDefinitions[i], access->token.line, true);
                foundMatch = true;
            }
        }
    }
}

static void compileShortCircuit(ASTNode* expression, bool destructive, StringDeduplicator& stringDeduplicator,
        vector<VarType>& varTypes, uint8_t depth, uint32_t innerLoopStart, uint8_t innerLoopDepth,
        vector<uint32_t>& breakAddresses, vector<WolfCallable*>& funcSignatures, WolfCallable* currentFunc,
        ClassTypeDef* classDef) {
    ShortCircuitNode* shortCircuit = (ShortCircuitNode*) expression;

    Type* returnType = shortCircuit->returnType;
    Type* leftType = shortCircuit->left->returnType;
    bool isAnd = shortCircuit->token.type == TOKEN_AND;

    compileStatement(shortCircuit->left, destructive, stringDeduplicator, varTypes, depth, innerLoopStart,
            innerLoopDepth, breakAddresses, funcSignatures, currentFunc, classDef);
    
    emitByte(OP_DUPLICATE, shortCircuit->token.line);

    if(leftType != &typeBool) {
        if(leftType == &typeAny || leftType == &typeNumber) {
            emitByte(OP_DETAG_AS, shortCircuit->token.line);
            emitByte(TAG_BOOL, shortCircuit->token.line);
        }
        else {
            emitByte(OP_CONVERT_STATIC, shortCircuit->token.line);
            emitByte(getTypeTag(leftType), shortCircuit->token.line);
            emitByte(TAG_BOOL, shortCircuit->token.line);
        }
    }

    uint32_t shortCircuitAddressStart;

    emitByte(OP_GOTO_COND, shortCircuit->token.line);
    if(isAnd) {
        uint32_t trueBlockStart = currentChunk->code.size() + 8;
        vector<uint8_t> trueBlockStartBytes = getIntBytes(trueBlockStart, 4);

        shortCircuitAddressStart = trueBlockStart - 4;

        emitByte(trueBlockStartBytes[0], shortCircuit->token.line);
        emitByte(trueBlockStartBytes[1], shortCircuit->token.line);
        emitByte(trueBlockStartBytes[2], shortCircuit->token.line);
        emitByte(trueBlockStartBytes[3], shortCircuit->token.line);

        emitByte(0, shortCircuit->token.line);
        emitByte(0, shortCircuit->token.line);
        emitByte(0, shortCircuit->token.line);
        emitByte(0, shortCircuit->token.line);
    }
    else {
        uint32_t falseBlockStart = currentChunk->code.size() + 8;
        vector<uint8_t> falseBlockStartBytes = getIntBytes(falseBlockStart, 4);
        
        shortCircuitAddressStart = falseBlockStart - 8;

        emitByte(0, shortCircuit->token.line);
        emitByte(0, shortCircuit->token.line);
        emitByte(0, shortCircuit->token.line);
        emitByte(0, shortCircuit->token.line);

        emitByte(falseBlockStartBytes[0], shortCircuit->token.line);
        emitByte(falseBlockStartBytes[1], shortCircuit->token.line);
        emitByte(falseBlockStartBytes[2], shortCircuit->token.line);
        emitByte(falseBlockStartBytes[3], shortCircuit->token.line);
    }

    emitByte(OP_POP, shortCircuit->token.line);
    compileStatement(shortCircuit->right, destructive, stringDeduplicator, varTypes, depth, innerLoopStart,
            innerLoopDepth, breakAddresses, funcSignatures, currentFunc, classDef);
    
    uint32_t shortCircuitAddress = currentChunk->code.size();
    vector<uint8_t> shortCircuitAddressBytes = getIntBytes(shortCircuitAddress, 4);

    currentChunk->code[shortCircuitAddressStart] = shortCircuitAddressBytes[0];
    currentChunk->code[shortCircuitAddressStart + 1] = shortCircuitAddressBytes[1];
    currentChunk->code[shortCircuitAddressStart + 2] = shortCircuitAddressBytes[2];
    currentChunk->code[shortCircuitAddressStart + 3] = shortCircuitAddressBytes[3];
}

static void compileCall(ASTNode* expression, bool destructive, StringDeduplicator& stringDeduplicator,
        vector<VarType>& varTypes, uint8_t depth, uint32_t innerLoopStart, uint8_t innerLoopDepth,
        vector<uint32_t>& breakAddresses, vector<WolfCallable*>& funcSignatures, WolfCallable* currentFunc,
        ClassTypeDef* classDef) {
    CallNode* call = (CallNode*) expression;

    int64_t paramSlotCount = call->args.size() * 3;

    Type* callableType = call->callable->returnType;

    for(int i = 0; i < call->args.size(); i++) {
        int64_t typeAndDepth = 1 << 8;
        typeAndDepth |= static_cast<int64_t>(getTypeTag(callableType->typeParams[i + 1]));

        Value nameString = Value(nullptr);

        emitConstant(Value(typeAndDepth), call->token.line, false);
        emitConstant(nameString, call->token.line, true);
        compileStatement(call->args[i], destructive, stringDeduplicator, varTypes, depth, innerLoopStart,
                innerLoopDepth, breakAddresses, funcSignatures, currentFunc, classDef);
    }

    if(call->callable->nodeType == AST_UNARY) {
        UnaryNode* callableUnary = (UnaryNode*) call->callable;
        if(callableUnary->token.type == TOKEN_VAR_GET) {
            if(callableUnary->inner->nodeType == AST_ACCESS) {
                AccessNode* access = (AccessNode*) callableUnary->inner;
                printf("Left type: %d\n", access->left->nodeType);
                compileStatement(access->left, false, stringDeduplicator, varTypes, depth,
                        innerLoopStart, innerLoopDepth, breakAddresses, funcSignatures, currentFunc,
                        classDef);
                paramSlotCount++;
            }
            else if(callableUnary->inner->nodeType == AST_IDENTIFIER && classDef != nullptr) {
                const char* name = callableUnary->inner->token.asString();
                Value nameString = createString(name, stringDeduplicator);

                for(int i = classDef->functionDefinitions.size() - 1; i >= 0; i--) {
                    if(classDef->functionDefinitions[i]->name == nameString.object) {
                        int64_t classSlot = currentFunc->paramTypes.size() * 3;
                        emitConstant(newIntValue(classSlot), callableUnary->inner->token.line, false);
                        emitByte(OP_ADD_FUNC_STACK_OFFSET, callableUnary->inner->token.line);
                        emitByte(OP_GET_OBJECT, callableUnary->inner->token.line);
                        break;
                    }
                }

                paramSlotCount++;
            }
        }
    }
    
    emitConstant(Value(paramSlotCount), call->token.line, false);

    compileStatement(call->callable, destructive, stringDeduplicator, varTypes, depth, innerLoopStart,
            innerLoopDepth, breakAddresses, funcSignatures, currentFunc, classDef);
    
    emitByte(OP_CALL, call->token.line);
}

static void compileInitializer(ASTNode* expression, bool destructive, StringDeduplicator& stringDeduplicator,
        vector<VarType>& varTypes, uint8_t depth, uint32_t innerLoopStart, uint8_t innerLoopDepth,
        vector<uint32_t>& breakAddresses, vector<WolfCallable*>& funcSignatures, WolfCallable* currentFunc,
        ClassTypeDef* classDef) {
    InitializerNode* initializer = (InitializerNode*) expression;

    Type* classType = initializer->classNode->returnType;
    ClassTypeDef* classTypeDef = classType->classDef;

    if(classTypeDef->initializer != nullptr) {
        printf("Doing custom initializer params\n");

        vector<Type*> argTypes = classTypeDef->initializer->paramTypes;

        for(int i = initializer->args.size() - 1; i >= 0; i--) {
            int64_t typeAndDepth = 1 << 8;
            typeAndDepth |= static_cast<int64_t>(getTypeTag(argTypes[i]));

            Value nameString = Value(nullptr);
            
            emitConstant(Value(typeAndDepth), initializer->token.line, false);
            emitConstant(nameString, initializer->token.line, true);
            compileStatement(initializer->args[i], destructive, stringDeduplicator, varTypes, depth,
                    innerLoopStart, innerLoopDepth, breakAddresses, funcSignatures, currentFunc, classDef);
        }
    }

    printf("Class type: %s\n", classType->name);
    
    for(int i = initializer->args.size() - 1; i >= 0; i--) {
        if(classTypeDef->initializer == nullptr) {
            compileStatement(initializer->args[i], destructive, stringDeduplicator, varTypes, depth,
                    innerLoopStart, innerLoopDepth, breakAddresses, funcSignatures, currentFunc, classDef);
        }
        else {
            emitConstant(Value(0LL), initializer->token.line, false);
        }
    }

    printf("Done with member vars\n");

    emitConstant(Value((int64_t) initializer->classNode->returnType), initializer->token.line, false);
    
    emitByte(OP_CREATE_CLASS_INSTANCE, initializer->token.line);

    if(classTypeDef->initializer != nullptr) {
        printf("Doing custom initializer\n");

        int64_t paramSlotCount = initializer->args.size() * 3 + 1;
        emitConstant(Value(paramSlotCount), initializer->token.line, false);
        emitConstant(Value(classTypeDef->initializer), initializer->token.line, true);
        emitByte(OP_CALL, initializer->token.line);
    }
}

static void compileVarDec(ASTNode* expression, bool destructive, StringDeduplicator& stringDeduplicator,
        vector<VarType>& varTypes, uint8_t depth, uint32_t innerLoopStart, uint8_t innerLoopDepth,
        vector<uint32_t>& breakAddresses, vector<WolfCallable*>& funcSignatures, WolfCallable* currentFunc,
        ClassTypeDef* classDef) {
    VarDecNode* varDec = (VarDecNode*) expression;

    Value nameString = getString(varDec->nameNode->token.asString(), stringDeduplicator);

    if(depth > 0) {
        VarType varTypeEntry = {
            .nameString = nameString,
            .type = varDec->typeNode->returnType,
            .depth = depth,
        };

        varTypes.push_back(varTypeEntry);
    }

    int64_t typeAndDepth = static_cast<int64_t>(depth) << 8;
    typeAndDepth |= static_cast<int64_t>(getTypeTag(varDec->typeNode->returnType));

    emitConstant(Value(typeAndDepth), varDec->token.line, false);
    emitConstant(nameString, varDec->token.line, true);
    if(varDec->initializerNode == nullptr) {
        emitConstant(Value(0LL), varDec->token.line, false);
    }
    else {
        compileStatement(varDec->initializerNode, destructive, stringDeduplicator, varTypes, depth,
                innerLoopStart, innerLoopDepth, breakAddresses, funcSignatures, currentFunc, classDef);
    }

    delete varDec->nameNode;
    delete (TypeNode*) varDec->typeNode;
}

static void compileBlock(ASTNode* expression, bool destructive, StringDeduplicator& stringDeduplicator,
        vector<VarType>& varTypes, uint8_t depth, uint32_t innerLoopStart, uint8_t innerLoopDepth,
        vector<uint32_t>& breakAddresses, vector<WolfCallable*>& funcSignatures, WolfCallable* currentFunc,
        ClassTypeDef* classDef) {
    depth++;
    
    BlockNode* block = (BlockNode*) expression;

    size_t statementCount = block->statements.size();

    for(size_t i = 0; i < statementCount; i++) {
        compileStatement(block->statements[i], destructive, stringDeduplicator, varTypes, depth,
                innerLoopStart, innerLoopDepth, breakAddresses, funcSignatures, currentFunc, classDef);
    }

    for(size_t i = 0; i < statementCount; i++) {
        block->statements.pop_back();
    }

    while(varTypes.back().depth == depth) {
        varTypes.pop_back();
    }

    emitByte(OP_END_BLOCK, block->token.line);
    emitByte(depth, block->token.line);
}

static void compileFunc(ASTNode* expression, bool destructive, StringDeduplicator& stringDeduplicator,
        vector<VarType>& varTypes, uint8_t depth, uint32_t innerLoopStart, uint8_t innerLoopDepth,
        vector<uint32_t>& breakAddresses, vector<WolfCallable*>& funcSignatures, WolfCallable* currentFunc,
        ClassTypeDef* classDef) {
    FuncNode* func = (FuncNode*) expression;

    Chunk* oldChunk = currentChunk;

    Value funcName;
    WolfCallable* funcSignature = nullptr;

    bool isLambda = false;
    
    if(func->nameNode != nullptr) {
        funcName = getString(func->nameNode->token.asString(), stringDeduplicator);

        if(classDef == nullptr) {
            for(int i = 0; i < funcSignatures.size(); i++) {
                if(funcSignatures[i]->name == funcName.object) {
                    funcSignature = funcSignatures[i];
                    break;
                }
            }

            if(funcSignature == nullptr) {
                errorAt(&func->token, "Couldn't find function");
            }
        }
        else {
            for(int i = 0; i < classDef->functionDefinitions.size(); i++) {
                if(classDef->functionDefinitions[i]->name == funcName.object) {
                    funcSignature = classDef->functionDefinitions[i];
                    break;
                }
            }

            if(funcSignature == nullptr) {
                if(funcName.object == getString("init", stringDeduplicator).object) {
                    if(classDef->initializer == nullptr) {
                        printf("Class initializer doesn't exist?\n");
                    }

                    funcSignature = classDef->initializer;
                }
                else {
                    errorAt(&func->token, "Couldn't find function");
                }
            }
        }
    }
    else {
        isLambda = true;

        funcName.object = nullptr;

        vector<Type*> paramTypes = {};

        for(int i = 0; i < func->paramTypeNodes.size(); i++) {
            paramTypes.push_back(typeCheckType(func->paramTypeNodes[i]));
        }

        funcSignature = new WolfCallable(
            typeCheckType(func->returnTypeNode),
            paramTypes,
            nullptr,
            new Chunk(),
            {},
            {},
            nullptr
        );

        compilerObjects.push_back(funcSignature);

        // TODO: THIS SHOULD BE MARKED
        registerObject(funcSignature);
    }

    currentChunk = funcSignature->chunk;

    depth = 0;

    vector<VarType> insideVarTypes = {};

    for(int i = 0; i < varTypes.size(); i++) {
        if(varTypes[i].depth == 0) {
            insideVarTypes.push_back(varTypes[i]);
        }
    }

    for(int i = 0; i < func->paramTypeNodes.size(); i++) {
        insideVarTypes.push_back({
            getString(func->paramNameNodes[i]->token.asString(), stringDeduplicator),
            typeCheckType(func->paramTypeNodes[i]),
            1
        });
    }

    for(int i = 0; i < varTypes.size(); i++) {
        if(varTypes[i].depth > 0) {
            if(!varTypes[i].type->isInstanceOf(&typeConst)) {
                VarType varType = varTypes[i];
                varType.type = createOrGetVariation(&typeConst, {varTypes[i].type});
                varType.depth = 1;
                insideVarTypes.push_back(varType);
            }
            else {
                VarType varType = varTypes[i];
                varType.depth = 1;
                insideVarTypes.push_back(varType);
            }
        }
    }

    vector<uint32_t> newBreakAddresses = {};

    printf("Function is%snull", funcSignature == nullptr ? " " : " not ");

    compileStatement(func->block, destructive, stringDeduplicator, insideVarTypes, depth, 0, 255,
            newBreakAddresses, funcSignatures, funcSignature, classDef);

    currentChunk = oldChunk;

    if(isLambda) {
        emitConstant(Value(funcSignature), func->token.line, true);
        emitByte(OP_DUPLICATE_LAMBDA, func->token.line);

        if(classDef != nullptr) {
            int64_t classSlot = currentFunc->paramTypes.size() * 3;
            emitConstant(newIntValue(classSlot), func->token.line, false);
            emitByte(OP_ADD_FUNC_STACK_OFFSET, func->token.line);
            emitByte(OP_FREEZE_CLASS_INSTANCE_TO_LAMBDA, func->token.line);
        }

        for(int i = 0; i < varTypes.size(); i++) {
            if(varTypes[i].depth > 0) {
                int varStackPosition = i * 3 + 2;
                if(currentFunc != nullptr) {
                    for(int j = 0; j < varTypes.size(); j++) {
                        if(varTypes[j].depth == 0) {
                            varStackPosition -= 3;
                        }
                        else {
                            break;
                        }
                    }
                }

                emitConstant(newIntValue(varStackPosition - 2), func->token.line, false);
                if(currentFunc != nullptr) {
                    emitByte(OP_ADD_FUNC_STACK_OFFSET, func->token.line);
                }
                emitByte(OP_GET_IN_PLACE, func->token.line);

                emitConstant(newIntValue(varStackPosition - 1), func->token.line, false);
                if(currentFunc != nullptr) {
                    emitByte(OP_ADD_FUNC_STACK_OFFSET, func->token.line);
                }
                emitByte(OP_GET_IN_PLACE, func->token.line);
                emitByte(OP_MARK_OBJECT_STACK_SLOT, func->token.line);

                emitConstant(newIntValue(varStackPosition), func->token.line, false);
                if(currentFunc != nullptr) {
                    emitByte(OP_ADD_FUNC_STACK_OFFSET, func->token.line);
                }
                emitByte(OP_GET_IN_PLACE, func->token.line);
                if(!varTypes[i].type->inPlace) {
                    emitByte(OP_MARK_OBJECT_STACK_SLOT, func->token.line);
                }

                emitByte(OP_FREEZE_TO_LAMBDA, func->token.line);
            }
        }
    }
}

static void compileIf(ASTNode* expression, bool destructive, StringDeduplicator& stringDeduplicator,
        vector<VarType>& varTypes, uint8_t depth, uint32_t innerLoopStart, uint8_t innerLoopDepth,
        vector<uint32_t>& breakAddresses, vector<WolfCallable*>& funcSignatures, WolfCallable* currentFunc,
        ClassTypeDef* classDef) {
    IfNode* ifNode = (IfNode*) expression;

    compileStatement(ifNode->condition, destructive, stringDeduplicator, varTypes, depth, innerLoopStart,
            innerLoopDepth, breakAddresses, funcSignatures, currentFunc, classDef);

    emitByte(OP_GOTO_COND, ifNode->token.line);
    uint32_t trueBlockStart = currentChunk->code.size() + 8;
    vector<uint8_t> trueBlockStartBytes = getIntBytes(trueBlockStart, 4);
    emitByte(trueBlockStartBytes[0], ifNode->token.line);
    emitByte(trueBlockStartBytes[1], ifNode->token.line);
    emitByte(trueBlockStartBytes[2], ifNode->token.line);
    emitByte(trueBlockStartBytes[3], ifNode->token.line);

    emitByte(0, ifNode->token.line);
    emitByte(0, ifNode->token.line);
    emitByte(0, ifNode->token.line);
    emitByte(0, ifNode->token.line);

    compileStatement(ifNode->trueBlock, destructive, stringDeduplicator, varTypes, depth, innerLoopStart,
            innerLoopDepth, breakAddresses, funcSignatures, currentFunc, classDef);

    uint32_t falseBlockStart = currentChunk->code.size();

    if(ifNode->falseBlock != nullptr) {
        falseBlockStart += 5;

        emitByte(OP_GOTO_NO_COND, ifNode->token.line);
        emitByte(0, ifNode->token.line);
        emitByte(0, ifNode->token.line);
        emitByte(0, ifNode->token.line);
        emitByte(0, ifNode->token.line);

        compileStatement(ifNode->falseBlock, destructive, stringDeduplicator, varTypes, depth,
                innerLoopStart, innerLoopDepth, breakAddresses, funcSignatures, currentFunc, classDef);

        uint32_t falseBlockEnd = currentChunk->code.size();
        vector<uint8_t> falseBlockEndBytes = getIntBytes(falseBlockEnd, 4);

        currentChunk->code[falseBlockStart - 4] = falseBlockEndBytes[0];
        currentChunk->code[falseBlockStart - 3] = falseBlockEndBytes[1];
        currentChunk->code[falseBlockStart - 2] = falseBlockEndBytes[2];
        currentChunk->code[falseBlockStart - 1] = falseBlockEndBytes[3];
    }

    vector<uint8_t> falseBlockStartBytes = getIntBytes(falseBlockStart, 4);

    currentChunk->code[trueBlockStart - 4] = falseBlockStartBytes[0];
    currentChunk->code[trueBlockStart - 3] = falseBlockStartBytes[1];
    currentChunk->code[trueBlockStart - 2] = falseBlockStartBytes[2];
    currentChunk->code[trueBlockStart - 1] = falseBlockStartBytes[3];
}

static void compileWhile(ASTNode* expression, bool destructive, StringDeduplicator& stringDeduplicator,
        vector<VarType>& varTypes, uint8_t depth, uint32_t innerLoopStart, uint8_t innerLoopDepth,
        vector<uint32_t>& breakAddresses, vector<WolfCallable*>& funcSignatures, WolfCallable* currentFunc,
        ClassTypeDef* classDef) {
    WhileNode* whileNode = (WhileNode*) expression;

    uint32_t loopStart = currentChunk->code.size();
    vector<uint8_t> loopStartBytes = getIntBytes(loopStart, 4);

    innerLoopStart = loopStart;
    innerLoopDepth = depth + 1;

    compileStatement(whileNode->condition, destructive, stringDeduplicator, varTypes, depth, innerLoopStart,
            innerLoopDepth, breakAddresses, funcSignatures, currentFunc, classDef);

    emitByte(OP_GOTO_COND, whileNode->token.line);
    uint32_t blockStart = currentChunk->code.size() + 8;
    vector<uint8_t> blockStartBytes = getIntBytes(blockStart, 4);
    emitByte(blockStartBytes[0], whileNode->token.line);
    emitByte(blockStartBytes[1], whileNode->token.line);
    emitByte(blockStartBytes[2], whileNode->token.line);
    emitByte(blockStartBytes[3], whileNode->token.line);

    emitByte(0, whileNode->token.line);
    emitByte(0, whileNode->token.line);
    emitByte(0, whileNode->token.line);
    emitByte(0, whileNode->token.line);

    vector<uint32_t> innerBreakAddresses = {};

    compileStatement(whileNode->block, destructive, stringDeduplicator, varTypes, depth, innerLoopStart,
            innerLoopDepth, innerBreakAddresses, funcSignatures, currentFunc, classDef);

    emitByte(OP_GOTO_NO_COND, whileNode->token.line);
    emitByte(loopStartBytes[0], whileNode->token.line);
    emitByte(loopStartBytes[1], whileNode->token.line);
    emitByte(loopStartBytes[2], whileNode->token.line);
    emitByte(loopStartBytes[3], whileNode->token.line);

    uint32_t blockEnd = currentChunk->code.size();
    vector<uint8_t> blockEndBytes = getIntBytes(blockEnd, 4);

    currentChunk->code[blockStart - 4] = blockEndBytes[0];
    currentChunk->code[blockStart - 3] = blockEndBytes[1];
    currentChunk->code[blockStart - 2] = blockEndBytes[2];
    currentChunk->code[blockStart - 1] = blockEndBytes[3];

    for(int i = 0; i < innerBreakAddresses.size(); i++) {
        uint32_t address = innerBreakAddresses[i];

        currentChunk->code[address] = blockEndBytes[0];
        currentChunk->code[address + 1] = blockEndBytes[1];
        currentChunk->code[address + 2] = blockEndBytes[2];
        currentChunk->code[address + 3] = blockEndBytes[3];
    }
}

static void compileForInRange(ASTNode* expression, bool destructive, StringDeduplicator& stringDeduplicator,
        vector<VarType>& varTypes, uint8_t depth, uint32_t innerLoopStart, uint8_t innerLoopDepth,
        vector<uint32_t>& breakAddresses, vector<WolfCallable*>& funcSignatures, WolfCallable* currentFunc,
        ClassTypeDef* classDef) {
    depth++;

    ForInRangeNode* forInRange = (ForInRangeNode*) expression;
    
    Type* varType = forInRange->varType->returnType;

    Value nameString = getString(forInRange->varName->token.asString(), stringDeduplicator);

    VarType varTypeEntry = {
        .nameString = nameString,
        .type = varType,
        .depth = depth,
    };

    varTypes.push_back(varTypeEntry);

    ASTNode* start = nullptr;
    ASTNode* end = nullptr;
    ASTNode* step = nullptr;

    int rangeArgCount = forInRange->rangeArgs.size();

    switch(rangeArgCount) {
        case 1: {
            end = forInRange->rangeArgs[0];
            break;
        }
        case 2: {
            start = forInRange->rangeArgs[0];
            end = forInRange->rangeArgs[1];
            break;
        }
        case 3: {
            start = forInRange->rangeArgs[0];
            end = forInRange->rangeArgs[1];
            step = forInRange->rangeArgs[2];
            break;
        }
    }

    if(start == nullptr) {
        Token startToken = Token();
        startToken.line = forInRange->token.line;
        startToken.type = TOKEN_NUMBER;
        startToken.start = nullptr;

        if(varType == &typeInt) {
            startToken.length = 0;
            start = literalNode(startToken);
        }
        else if(varType == &typeFloat) {
            startToken.length = 1;
            start = literalNode(startToken);
        }
        else {
            startToken.length = 0;

            Token fakeAs = startToken;
            fakeAs.type = TOKEN_AS;
            
            start = binaryNode(fakeAs, literalNode(startToken), forInRange->varType->duplicate());
        }

        start->returnType = varType;
    }

    if(step == nullptr) {
        Token stepToken = Token();
        stepToken.line = forInRange->token.line;
        stepToken.type = TOKEN_NUMBER;
        stepToken.start = nullptr;

        if(varType == &typeInt) {
            stepToken.length = 2;
            step = literalNode(stepToken);
        }
        else if(varType == &typeFloat) {
            stepToken.length = 3;
            step = literalNode(stepToken);
        }
        else {
            stepToken.length = 2;

            Token fakeAs = stepToken;
            fakeAs.type = TOKEN_AS;
            
            step = binaryNode(fakeAs, literalNode(stepToken), forInRange->varType->duplicate());
        }
        
        step->returnType = varType;
    }

    int64_t typeAndDepth = static_cast<int64_t>(depth) << 8;
    typeAndDepth |= static_cast<int64_t>(getTypeTag(forInRange->varType->returnType));

    emitConstant(Value(typeAndDepth), forInRange->token.line, false);
    emitConstant(nameString, forInRange->token.line, true);
    compileStatement(start, destructive, stringDeduplicator, varTypes, depth, innerLoopStart, innerLoopDepth,
            breakAddresses, funcSignatures, currentFunc, classDef);

    uint32_t loopStart = currentChunk->code.size();
    vector<uint8_t> loopStartBytes = getIntBytes(loopStart, 4);

    innerLoopStart = loopStart;
    innerLoopDepth = depth + 1;
    
    Token varGetToken = Token();
    varGetToken.line = forInRange->token.line;
    varGetToken.type = TOKEN_VAR_GET;

    ASTNode* varGet = unaryNode(varGetToken, forInRange->varName->duplicate());
    varGet->returnType = varType;

    Token lessToken = varGetToken;
    lessToken.type = TOKEN_LESS;

    compileStatement(binaryNode(lessToken, varGet->duplicate(), end), destructive, stringDeduplicator,
            varTypes, depth, innerLoopStart, innerLoopDepth, breakAddresses, funcSignatures, currentFunc,
            classDef);
    
    emitByte(OP_GOTO_COND, forInRange->token.line);
    uint32_t blockStart = currentChunk->code.size() + 8;
    vector<uint8_t> blockStartBytes = getIntBytes(blockStart, 4);
    emitByte(blockStartBytes[0], forInRange->token.line);
    emitByte(blockStartBytes[1], forInRange->token.line);
    emitByte(blockStartBytes[2], forInRange->token.line);
    emitByte(blockStartBytes[3], forInRange->token.line);

    emitByte(0, forInRange->token.line);
    emitByte(0, forInRange->token.line);
    emitByte(0, forInRange->token.line);
    emitByte(0, forInRange->token.line);

    vector<uint32_t> innerBreakAddresses = {};
    compileStatement(forInRange->block, destructive, stringDeduplicator, varTypes, depth, innerLoopStart,
            innerLoopDepth, innerBreakAddresses, funcSignatures, currentFunc, classDef);
    
    Token popToken = varGetToken;
    popToken.type = TOKEN_POP;
    
    Token equalToken = varGetToken;
    equalToken.type = TOKEN_EQUAL;

    Token plusToken = varGetToken;
    plusToken.type = TOKEN_PLUS;
    
    ASTNode* sum = binaryNode(plusToken, varGet, step);
    sum->returnType = varType;

    ASTNode* assignment = binaryNode(equalToken, forInRange->varName, sum);
    assignment->returnType = varType;

    compileStatement(unaryNode(popToken, assignment), destructive, stringDeduplicator, varTypes, depth,
            innerLoopStart, innerLoopDepth, breakAddresses, funcSignatures, currentFunc, classDef);

    emitByte(OP_GOTO_NO_COND, forInRange->token.line);
    emitByte(loopStartBytes[0], forInRange->token.line);
    emitByte(loopStartBytes[1], forInRange->token.line);
    emitByte(loopStartBytes[2], forInRange->token.line);
    emitByte(loopStartBytes[3], forInRange->token.line);

    uint32_t blockEnd = currentChunk->code.size();
    vector<uint8_t> blockEndBytes = getIntBytes(blockEnd, 4);

    currentChunk->code[blockStart - 4] = blockEndBytes[0];
    currentChunk->code[blockStart - 3] = blockEndBytes[1];
    currentChunk->code[blockStart - 2] = blockEndBytes[2];
    currentChunk->code[blockStart - 1] = blockEndBytes[3];

    for(int i = 0; i < innerBreakAddresses.size(); i++) {
        uint32_t address = innerBreakAddresses[i];

        currentChunk->code[address] = blockEndBytes[0];
        currentChunk->code[address + 1] = blockEndBytes[1];
        currentChunk->code[address + 2] = blockEndBytes[2];
        currentChunk->code[address + 3] = blockEndBytes[3];
    }

    while(varTypes.back().depth == depth) {
        varTypes.pop_back();
    }

    emitByte(OP_END_BLOCK, forInRange->token.line);
    emitByte(depth, forInRange->token.line);
}

static void compileClassOrStruct(ASTNode* expression, bool destructive,
        StringDeduplicator& stringDeduplicator, vector<VarType>& varTypes, uint8_t depth,
        uint32_t innerLoopStart, uint8_t innerLoopDepth, vector<uint32_t>& breakAddresses,
        vector<WolfCallable*>& funcSignatures, WolfCallable* currentFunc, ClassTypeDef* classDef) {
    ClassOrStructNode* classOrStruct = (ClassOrStructNode*) expression;

    Type* type = classOrStruct->returnType;
    classDef = type->classDef;

    depth++;

    for(int i = 0; i < classOrStruct->members.size(); i++) {
        if (classOrStruct->members[i]->nodeType == AST_VAR_DEC) continue;

        compileStatement(classOrStruct->members[i], destructive, stringDeduplicator, varTypes, depth,
                innerLoopStart, innerLoopDepth, breakAddresses, funcSignatures, currentFunc, classDef);
    }
}

static void compileStatement(ASTNode* expression, bool destructive, StringDeduplicator& stringDeduplicator,
        vector<VarType>& varTypes, uint8_t depth, uint32_t innerLoopStart, uint8_t innerLoopDepth,
        vector<uint32_t>& breakAddresses, vector<WolfCallable*>& funcSignatures, WolfCallable* currentFunc,
        ClassTypeDef* classDef) {
    switch(expression->nodeType) {
        case AST_LITERAL: {
            compileLiteral(expression, stringDeduplicator, varTypes, depth);
            break;
        }
        case AST_IDENTIFIER: {
            compileIdentifier(expression, stringDeduplicator, varTypes, funcSignatures, currentFunc,
                    classDef);
            break;
        }
        case AST_STATEMENT_TOKEN: {
            compileStatementToken(expression, stringDeduplicator, varTypes, depth, innerLoopStart,
                    innerLoopDepth, breakAddresses);
            break;
        }
        case AST_RETURN: {
            compileReturn(expression, destructive, stringDeduplicator, varTypes, depth, innerLoopStart,
                    innerLoopDepth, breakAddresses, funcSignatures, currentFunc, classDef);
            if (destructive) delete (ReturnNode*) expression;
            return;
        }
        case AST_UNARY: {
            compileUnary(expression, destructive, stringDeduplicator, varTypes, depth, innerLoopStart,
                    innerLoopDepth, breakAddresses, funcSignatures, currentFunc, classDef);
            if (destructive) delete (UnaryNode*) expression;
            return;
        }
        case AST_BINARY: {
            compileBinary(expression, destructive, stringDeduplicator, varTypes, depth, innerLoopStart,
                    innerLoopDepth, breakAddresses, funcSignatures, currentFunc, classDef);
            if (destructive) delete (BinaryNode*) expression;
            return;
        }
        case AST_ACCESS: {
            compileAccess(expression, destructive, stringDeduplicator, varTypes, depth, innerLoopStart,
                    innerLoopDepth, breakAddresses, funcSignatures, currentFunc, classDef);
            if (destructive) delete (AccessNode*) expression;
            return;
        }
        case AST_SHORT_CIRCUIT: {
            compileShortCircuit(expression, destructive, stringDeduplicator, varTypes, depth, innerLoopStart,
                    innerLoopDepth, breakAddresses, funcSignatures, currentFunc, classDef);
            if (destructive) delete (ShortCircuitNode*) expression;
            return;
        }
        case AST_CALL: {
            compileCall(expression, destructive, stringDeduplicator, varTypes, depth, innerLoopStart,
                    innerLoopDepth, breakAddresses, funcSignatures, currentFunc, classDef);
            if (destructive) delete (CallNode*) expression;
            return;
        }
        case AST_INITIALIZER: {
            compileInitializer(expression, destructive, stringDeduplicator, varTypes, depth, innerLoopStart,
                    innerLoopDepth, breakAddresses, funcSignatures, currentFunc, classDef);
            if (destructive) delete (InitializerNode*) expression;
            return;
        }
        case AST_VAR_DEC: {
            compileVarDec(expression, destructive, stringDeduplicator, varTypes, depth, innerLoopStart,
                    innerLoopDepth, breakAddresses, funcSignatures, currentFunc, classDef);
            if (destructive) delete (VarDecNode*) expression;
            return;
        }
        case AST_BLOCK: {
            compileBlock(expression, destructive, stringDeduplicator, varTypes, depth, innerLoopStart,
                    innerLoopDepth, breakAddresses, funcSignatures, currentFunc, classDef);
            if (destructive) delete (BlockNode*) expression;
            return;
        }
        case AST_FUNC: {
            compileFunc(expression, destructive, stringDeduplicator, varTypes, depth, innerLoopStart,
                    innerLoopDepth, breakAddresses, funcSignatures, currentFunc, classDef);
            if (destructive) delete (FuncNode*) expression;
            return;
        }
        case AST_IF: {
            compileIf(expression, destructive, stringDeduplicator, varTypes, depth, innerLoopStart,
                    innerLoopDepth, breakAddresses, funcSignatures, currentFunc, classDef);
            if (destructive) delete (IfNode*) expression;
            return;
        }
        case AST_WHILE: {
            compileWhile(expression, destructive, stringDeduplicator, varTypes, depth, innerLoopStart,
                    innerLoopDepth, breakAddresses, funcSignatures, currentFunc, classDef);
            if (destructive) delete (WhileNode*) expression;
            return;
        }
        case AST_FOR_IN_RANGE: {
            compileForInRange(expression, destructive, stringDeduplicator, varTypes, depth, innerLoopStart,
                    innerLoopDepth, breakAddresses, funcSignatures, currentFunc, classDef);
            if (destructive) delete (ForInRangeNode*) expression;
            return;
        }
        case AST_CLASS_OR_STRUCT: {
            compileClassOrStruct(expression, destructive, stringDeduplicator, varTypes, depth,
                    innerLoopStart, innerLoopDepth, breakAddresses, funcSignatures, currentFunc, classDef);
            if (destructive) delete (ClassOrStructNode*) expression;
            return;
        }
    }

    if (destructive) delete (TokenNode*) expression;
}

bool compile(const char* source, Chunk* chunk, StringDeduplicator& stringDeduplicator) {
    compilerObjects = {};

    getScanner() = Scanner(source);

    parser = Parser();
    currentChunk = chunk;

    advance();
    advance();
    vector<ASTNode*> statementsList = getStatements(stringDeduplicator, 0);

    if(parser.hadError) {
        endCompile();
        return false;
    }

    vector<WolfCallable*> funcSignatures = {};

    vector<VarType> varTypes = {};

    for(int i = 0; i < statementsList.size(); i++) {
        if(statementsList[i]->nodeType == AST_CLASS_OR_STRUCT) {
            printf("i: %d\n", i);

            ClassOrStructNode* classOrStruct = (ClassOrStructNode*) statementsList[i];

            char* name = classOrStruct->nameNode->token.asString();
            String* nameString = (String*) createString(name, stringDeduplicator).object;

            ClassTypeDef* classTypeDef = new ClassTypeDef(nameString, {}, {}, {}, nullptr);
            compilerObjects.push_back(classTypeDef);
            // TODO: This should be marked
            registerObject(classTypeDef);

            Type* type = new Type();
            type->name = name;
            type->inPlace = false;
            type->inherits = &typeUserDefinedClass;
            type->classDef = classTypeDef;

            printf("Name: %s\n", name);
            parser.typeStringMatcher.addString(name, type);
            printf("Retrieved type: %s\n", parser.typeStringMatcher.checkResult(name, &typeError)->name);

            userDefinedClassTypes.push_back(type);
            compilerObjects.pop_back();

            classOrStruct->returnType = type;
            
            printf("%d\n", classTypeDef->functionDefinitions.size());

            for(int i = 0; i < classOrStruct->members.size(); i++) {
                if(!classTypeDef->functionDefinitions.empty()) {
                    printf("Prev func: %s\n",
                            getString(Value(classTypeDef->functionDefinitions.back()->name)));
                }

                ASTNode* member = classOrStruct->members[i];

                if(member->nodeType == AST_VAR_DEC) {
                    VarDecNode* varDec = (VarDecNode*) member;

                    Value nameValue = createString(varDec->nameNode->token.asString(), stringDeduplicator);
                    classTypeDef->varNames.push_back((String*) nameValue.object);

                    Type* varType = typeCheckType(varDec->typeNode);
                    classTypeDef->varTypes.push_back(varType);

                    if(varDec->initializerNode != nullptr) {
                        const char* errorMessage = "Class member variables may not have initializers";
                        errorAt(&varDec->initializerNode->token, errorMessage);
                        continue;
                    }
                }
                else {
                    FuncNode* func = (FuncNode*) member;

                    Type* returnType = typeCheckType(func->returnTypeNode);
                    func->returnTypeNode->returnType = returnType;

                    vector<Type*> paramTypes = {};
                    for(int i = 0; i < func->paramTypeNodes.size(); i++) {
                        paramTypes.push_back(typeCheckType(func->paramTypeNodes[i]));
                    }

                    printf("%d params\n", paramTypes.size());

                    Value funcName = createString(func->nameNode->token.asString(), stringDeduplicator);

                    WolfCallable* funcSignature = new WolfCallable(
                        returnType,
                        paramTypes,
                        (String*) funcName.object,
                        new Chunk(),
                        {},
                        {},
                        nullptr
                    );

                    if(!classTypeDef->functionDefinitions.empty()) {
                        printf("Prev func: %s\n",
                                getString(Value(classTypeDef->functionDefinitions.back()->name)));
                    }

                    if(getString("init", stringDeduplicator).object == funcName.object) {
                        if(returnType != type) {
                            errorAt(&func->token, "Initializer must return class type");
                        }
                        
                        classTypeDef->initializer = funcSignature;
                    }
                    else {
                        classTypeDef->functionDefinitions.push_back(funcSignature);
                        printf("Added func %s\n",
                                getString(Value(classTypeDef->functionDefinitions.back()->name)));
                    }

                    // TODO: THIS SHOULD BE MARKED
                    registerObject(funcSignature);
                }
            }

            printf("Done handling class\n");
        }
    }

    for(int i = 0; i < statementsList.size(); i++) {
        if(statementsList[i]->nodeType == AST_FUNC) {
            FuncNode* func = (FuncNode*) statementsList[i];

            vector<Type*> paramTypes = {};

            for(int i = 0; i < func->paramTypeNodes.size(); i++) {
                paramTypes.push_back(typeCheckType(func->paramTypeNodes[i]));
            }

            WolfCallable* funcSignature = new WolfCallable(
                typeCheckType(func->returnTypeNode),
                paramTypes,
                (String*) getString(func->nameNode->token.asString(), stringDeduplicator).object,
                new Chunk(),
                {},
                {},
                nullptr
            );

            compilerObjects.push_back(funcSignature);

            // TODO: THIS SHOULD BE MARKED
            registerObject(funcSignature);

            funcSignatures.push_back(funcSignature);
        }
        else if(statementsList[i]->nodeType == AST_VAR_DEC) {
            VarDecNode* varDec = (VarDecNode*) statementsList[i];

            Type* firstType = typeCheckStatement(varDec->typeNode, stringDeduplicator,
                    varTypes, 0, funcSignatures, &typeError, nullptr);

            char* originalName = varDec->nameNode->token.asString();
            Value nameString = getString(originalName, stringDeduplicator);

            VarType varTypeEntry = {
                .nameString = nameString,
                .type = firstType,
                .depth = 0,
            };

            varTypes.push_back(varTypeEntry);
        }
    }

    #ifdef DEBUG_PRINT_CODE
        printf("AST: \n");
    #endif
    for(int i = 0; i < statementsList.size(); i++) {
        printf("i: %d\n", i);
        printf("Expression type: %d\n", statementsList[i]->nodeType);
        if(parser.hadError) {
            printf("Had error\n");
        }

        if(!parser.hadError) {
            typeCheckStatement(statementsList[i], stringDeduplicator, varTypes, 0, funcSignatures,
                    &typeError, nullptr);
        }
        if(!parser.hadError) {
            #ifdef DEBUG_PRINT_CODE
                statementsList[i]->print();
                printf("\n");
            #endif
            vector<uint32_t> breakAddresses = {};
            compileStatement(statementsList[i], true, stringDeduplicator, varTypes, 0, 0, 255,
                    breakAddresses, funcSignatures, nullptr, nullptr);
        }
    }

    while(!varTypes.empty()) {
        varTypes.pop_back();
    }

    consume(TOKEN_EOF, "Expected end of expression.");
    endCompile();

    compilerObjects = {};
    return !parser.hadError;
}