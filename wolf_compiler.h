#ifndef wolf_compiler_h
#define wolf_compiler_h

#include "wolf_chunk.h"
#include "wolf_vm.h"
#include "wolf_scanner.h"

typedef enum {
    AST_LITERAL,
    AST_UNARY,
    AST_BINARY,
} ASTNodeType;

struct ASTNode {
    ASTNodeType nodeType;
    Token token;
    ASTNode* operand1;
    ASTNode* operand2;
};

ASTNode literalNode(Value value);
ASTNode unaryNode(ASTNode* operand);
ASTNode binaryNode(ASTNode* left, ASTNode* right);

bool compile(const char* source, Chunk* chunk);

#endif