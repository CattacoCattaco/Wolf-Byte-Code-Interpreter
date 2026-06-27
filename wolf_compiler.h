#ifndef wolf_compiler_h
#define wolf_compiler_h

#include "wolf_chunk.h"
#include "wolf_scanner.h"

struct VarType {
    Value nameString;
    Type type;
};

typedef enum {
    AST_LITERAL,
    AST_IDENTIFIER,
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

    ASTNode* duplicate() {
        ASTNode* result = new ASTNode();

        result->nodeType = nodeType;
        result->token = token;
        result->returnType = returnType;

        result->operand1 = operand1 == nullptr ? operand1 : operand1->duplicate();
        result->operand2 = operand2 == nullptr ? operand2 : operand2->duplicate();
        result->operand3 = operand3 == nullptr ? operand3 : operand3->duplicate();

        return result;
    }

    void print() {
        switch(nodeType) {
            case AST_TYPE:
            case AST_LITERAL:
            case AST_IDENTIFIER: {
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
                switch(token.type) {
                    case TOKEN_IF: {
                        printf("(");
                        operand1->print();
                        printf(" if ");
                        operand3->print();
                        printf(" else ");
                        operand2->print();
                        printf(")");
                        break;
                    }
                    case TOKEN_VAR_DEC: {
                        printf("(");
                        operand1->print();
                        printf(" ");
                        operand2->print();
                        printf(" = ");
                        operand3->print();
                        printf(")");
                        break;
                    }
                }
                
            }
        }
    }
};

ASTNode* literalNode(Token valueToken);
ASTNode* identifierNode(Token identifierToken);
ASTNode* typeNode(Token identifierToken);
ASTNode* typeNode(Type type, Token fakeToken);
ASTNode* unaryNode(Token opToken, ASTNode* operand);
ASTNode* binaryNode(Token opToken, ASTNode* left, ASTNode* right);
ASTNode* ternaryNode(Token opToken, ASTNode* operand1, ASTNode* operand2, ASTNode* operand3);

bool compile(const char* source, Chunk* chunk, StringDeduplicator& stringDeduplicator);

#endif