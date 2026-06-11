#ifndef wolf_compiler_h
#define wolf_compiler_h

#include "wolf_chunk.h"
#include "wolf_vm.h"
#include "wolf_scanner.h"

typedef enum {
    AST_LITERAL,
    AST_TYPE,
    AST_UNARY,
    AST_BINARY,
    AST_TERNARY,
} ASTNodeType;

struct ASTNode {
    ASTNodeType nodeType;
    Token token;
    ASTNode* operand1;
    ASTNode* operand2;
    ASTNode* operand3;
    Type returnType;

    void print() {
        switch(nodeType) {
            case AST_TYPE:
            case AST_LITERAL: {
                printf(token.asString());
                break;
            }
            case AST_UNARY: {
                printf("(");
                printf(token.asString());
                printf(" ");
                operand1->print();
                printf(")");
                break;
            }
            case AST_BINARY: {
                printf("(");
                operand1->print();
                printf(" ");
                printf(token.asString());
                printf(" ");
                operand2->print();
                printf(")");
                break;
            }
            case AST_TERNARY: {
                printf("(");
                operand1->print();
                printf(" if ");
                operand3->print();
                printf(" else ");
                operand2->print();
                printf(")");
                break;
            }
        }
    }
};

ASTNode* literalNode(Token valueToken);
ASTNode* typeNode(Token identifierToken);
ASTNode* unaryNode(Token opToken, ASTNode* operand);
ASTNode* binaryNode(Token opToken, ASTNode* left, ASTNode* right);

bool compile(const char* source, Chunk* chunk, StringDeduplicator& stringDeduplicator);

#endif