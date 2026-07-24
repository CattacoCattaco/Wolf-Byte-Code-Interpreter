#ifndef wolf_compiler_h
#define wolf_compiler_h

#include "wolf_chunk.h"
#include "wolf_scanner.h"

struct VarType {
    Value nameString;
    Type* type;
    uint8_t depth;
};

typedef enum {
    AST_LITERAL,
    AST_IDENTIFIER,
    AST_TYPE,
    AST_STATEMENT_TOKEN,
    AST_RETURN,
    AST_UNARY,
    AST_BINARY,
    AST_TERNARY,
    AST_SHORT_CIRCUIT,
    AST_CALL,
    AST_BLOCK,
    AST_FUNC,
    AST_IF,
    AST_WHILE,
    AST_FOR_IN_RANGE,
} ASTNodeType;

struct ASTNode {
    ASTNodeType nodeType;
    Token token;
    Type* returnType;

    virtual ASTNode* duplicate() {
        ASTNode* result = new ASTNode();

        result->nodeType = nodeType;
        result->token = token;
        result->returnType = returnType;

        return result;
    }

    virtual void print() {
        printf(token.asString());
    }
};

struct TokenNode: ASTNode {
    TokenNode(ASTNodeType newNodeType, Token newToken, Type* newReturnType) {
        nodeType = newNodeType;
        token = newToken;
        returnType = newReturnType;
    }
};

struct TypeNode: ASTNode {
    vector<ASTNode*> typeParameters;

    TypeNode(Token identifierToken, Type* newReturnType, vector<ASTNode*> newTypeParameters) {
        nodeType = AST_TYPE;
        token = identifierToken;
        returnType = newReturnType;
        typeParameters = newTypeParameters;
    }

    ASTNode* duplicate() {
        vector<ASTNode*> typeParametersDuplicate = {};

        for(int i = 0; i < typeParameters.size(); i++) {
            typeParametersDuplicate.push_back(typeParameters[i]->duplicate());
        }

        return new TypeNode(
            token,
            returnType,
            typeParametersDuplicate
        );
    }

    void print() {
        printf(token.asString());
    }
};

struct ReturnNode: ASTNode {
    ASTNode* returnValue;

    ReturnNode(Token newToken, Type* newReturnType, ASTNode* newReturnValue) {
        nodeType = AST_RETURN;
        token = newToken;
        returnType = newReturnType;
        returnValue = newReturnValue;
    }

    ASTNode* duplicate() {
        return new ReturnNode(
            token,
            returnType,
            returnValue->duplicate()
        );
    }

    void print() {
        printf("return");
        if(returnValue != nullptr) {
            printf(" ");
            returnValue->print();
        }
    }
};

struct UnaryNode: ASTNode {
    ASTNode* inner;

    UnaryNode(Token newToken, Type* newReturnType, ASTNode* newInner) {
        nodeType = AST_UNARY;
        token = newToken;
        returnType = newReturnType;
        inner = newInner;
    }

    ASTNode* duplicate() {
        return new UnaryNode(
            token,
            returnType,
            inner->duplicate()
        );
    }

    void print() {
        printf("(");
        printf(token.asString());
        printf(" ");
        inner->print();
        printf(")");
    }
};

struct BinaryNode: ASTNode {
    ASTNode* left;
    ASTNode* right;

    BinaryNode(Token newToken, Type* newReturnType, ASTNode* newLeft, ASTNode* newRight) {
        nodeType = AST_BINARY;
        token = newToken;
        returnType = newReturnType;
        left = newLeft;
        right = newRight;
    }

    ASTNode* duplicate() {
        return new BinaryNode(
            token,
            returnType,
            left->duplicate(),
            right->duplicate()
        );
    }

    void print() {
        printf("(");
        left->print();
        printf(" ");
        printf(token.asString());
        printf(" ");
        right->print();
        printf(")");
    }
};

struct TernaryNode: ASTNode {
    ASTNode* operand1;
    ASTNode* operand2;
    ASTNode* operand3;

    TernaryNode(Token newToken, Type* newReturnType, ASTNode* newOperand1, ASTNode* newOperand2,
                ASTNode* newOperand3) {
        nodeType = AST_TERNARY;
        token = newToken;
        returnType = newReturnType;
        operand1 = newOperand1;
        operand2 = newOperand2;
        operand3 = newOperand3;
    }

    ASTNode* duplicate() {
        return new TernaryNode(
            token,
            returnType,
            operand1->duplicate(),
            operand2->duplicate(),
            operand3->duplicate()
        );
    }

    void print() {
        switch(token.type) {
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
};

struct ShortCircuitNode: ASTNode {
    ASTNode* left;
    ASTNode* right;

    ShortCircuitNode(Token newToken, Type* newReturnType, ASTNode* newLeft, ASTNode* newRight) {
        nodeType = AST_SHORT_CIRCUIT;
        token = newToken;
        returnType = newReturnType;
        left = newLeft;
        right = newRight;
    }

    ASTNode* duplicate() {
        return new ShortCircuitNode(
            token,
            returnType,
            left->duplicate(),
            right->duplicate()
        );
    }

    void print() {
        printf("(");
        left->print();
        printf(" ");
        printf(token.asString());
        printf(" ");
        right->print();
        printf(")");
    }
};

struct CallNode: ASTNode {
    ASTNode* callable;
    vector<ASTNode*> args;

    CallNode(Token newToken, Type* newReturnType, ASTNode* newCallable, vector<ASTNode*> newArgs) {
        nodeType = AST_CALL;
        token = newToken;
        returnType = newReturnType;
        callable = newCallable;
        args = newArgs;
    }

    ASTNode* duplicate() {
        vector<ASTNode*> newArgs = {};

        for(int i = 0; i < args.size(); i++) {
            newArgs.push_back(args[i]->duplicate());
        }

        return new CallNode(
            token,
            returnType,
            callable->duplicate(),
            newArgs
        );
    }

    void print() {
        printf("( ");
        callable->print();
        printf("(");
        for(int i = 0; i < args.size(); i++) {
            args[i]->print();

            if(i < args.size() - 1) {
                printf(", ");
            }
        }
        printf(") )");
    }
};

struct BlockNode: ASTNode {
    vector<ASTNode*> statements;
    uint8_t depth;

    BlockNode(Token newToken, Type* newReturnType, vector<ASTNode*> newStatements, uint8_t newDepth) {
        nodeType = AST_BLOCK;
        token = newToken;
        returnType = newReturnType;
        statements = newStatements;
        depth = newDepth;
    }

    ASTNode* duplicate() {
        BlockNode* copiedBlock = new BlockNode(
            token,
            returnType,
            {},
            depth
        );

        size_t statementCount = statements.size();

        for(size_t i = 0; i < statementCount; i++) {
            copiedBlock->statements.push_back(statements[i]);
        }

        return copiedBlock;
    }

    void print() {
        printf(":\n");

        size_t statementCount = statements.size();

        for(size_t i = 0; i < statementCount; i++) {
            for(uint8_t j = 0; j < depth; j++) {
                printf("\t");
            }
            statements[i]->print();
            printf("\n");
        }

        for(uint8_t j = 0; j < depth - 1; j++) {
            printf("\t");
        }
        printf("end\n");
    }
};

struct FuncNode: ASTNode {
    ASTNode* returnTypeNode;
    vector<ASTNode*> paramTypeNodes;
    vector<ASTNode*> paramNameNodes;
    ASTNode* nameNode;
    ASTNode* block;

    FuncNode(Token newToken, Type* newReturnType, ASTNode* newReturnTypeNode,
            vector<ASTNode*> newParamTypeNodes, vector<ASTNode*> newParamNameNodes, ASTNode* newNameNode,
            ASTNode* newBlock) {
        nodeType = AST_FUNC;
        token = newToken;
        returnType = newReturnType;
        returnTypeNode = newReturnTypeNode;
        paramTypeNodes = newParamTypeNodes;
        paramNameNodes = newParamNameNodes;
        nameNode = newNameNode;
        block = newBlock;
    }

    ASTNode* duplicate() {
        vector<ASTNode*> newParamTypeNodes = {};

        for(int i = 0; i < paramTypeNodes.size(); i++) {
            newParamTypeNodes.push_back(paramTypeNodes[i]->duplicate());
        }

        vector<ASTNode*> newParamNameNodes = {};

        for(int i = 0; i < paramNameNodes.size(); i++) {
            newParamNameNodes.push_back(newParamNameNodes[i]->duplicate());
        }
        
        return new FuncNode(
            token,
            returnType,
            returnTypeNode->duplicate(),
            newParamTypeNodes,
            newParamNameNodes,
            nameNode->duplicate(),
            block->duplicate()
        );
    }

    void print() {
        returnTypeNode->print();
        printf(" ");
        nameNode->print();
        printf("(");
        for(int i = 0; i < paramNameNodes.size(); i++) {
            paramNameNodes[i]->print();
            printf(" ");
            paramTypeNodes[i]->print();

            if(i < paramNameNodes.size() - 1) {
                printf(", ");
            }
        }
        printf(")");
        block->print();
    }
};

struct IfNode: ASTNode {
    ASTNode* condition;
    ASTNode* trueBlock;
    ASTNode* falseBlock;

    IfNode(Token newToken, Type* newReturnType, ASTNode* newCondition, ASTNode* newTrueBlock,
                ASTNode* newFalseBlock) {
        nodeType = AST_IF;
        token = newToken;
        returnType = newReturnType;
        condition = newCondition;
        trueBlock = newTrueBlock;
        falseBlock = newFalseBlock;
    }

    ASTNode* duplicate() {
        return new IfNode(
            token,
            returnType,
            condition->duplicate(),
            trueBlock->duplicate(),
            falseBlock->duplicate()
        );
    }

    void print() {
        printf("if ");
        condition->print();
        trueBlock->print();
        if(falseBlock == nullptr) {
            return;
        }

        if(falseBlock->token.type == TOKEN_ELIF) {
            printf("el");
        }
        else {
            printf("else");
        }
        falseBlock->print();
    }
};

struct WhileNode: ASTNode {
    ASTNode* condition;
    ASTNode* block;

    WhileNode(Token newToken, Type* newReturnType, ASTNode* newCondition, ASTNode* newBlock) {
        nodeType = AST_WHILE;
        token = newToken;
        returnType = newReturnType;
        condition = newCondition;
        block = newBlock;
    }

    ASTNode* duplicate() {
        return new WhileNode(
            token,
            returnType,
            condition->duplicate(),
            block->duplicate()
        );
    }

    void print() {
        printf("while ");
        condition->print();
        block->print();
    }
};

struct ForInRangeNode: ASTNode {
    ASTNode* varType;
    ASTNode* varName;
    vector<ASTNode*> rangeArgs;
    ASTNode* block;

    ForInRangeNode(Token newToken, Type* newReturnType, ASTNode* newVarType, ASTNode* newVarName,
            vector<ASTNode*> newRangeArgs, ASTNode* newBlock) {
        nodeType = AST_FOR_IN_RANGE;
        token = newToken;
        returnType = newReturnType;
        varType = newVarType;
        varName = newVarName;
        rangeArgs = newRangeArgs;
        block = newBlock;
    }

    ASTNode* duplicate() {
        vector<ASTNode*> duplicateRangeArgs = {};

        for(int i = 0; i < rangeArgs.size(); i++) {
            duplicateRangeArgs.push_back(rangeArgs[i]->duplicate());
        }

        return new ForInRangeNode(
            token,
            returnType,
            varType->duplicate(),
            varName->duplicate(),
            duplicateRangeArgs,
            block->duplicate()
        );
    }

    void print() {
        printf("for ");
        varType->print();
        varName->print();
        printf(" in range(");
        for(int i = 0; i < rangeArgs.size(); i++) {
            rangeArgs[i]->print();

            if(i < rangeArgs.size() - 1) {
                printf(", ");
            }
        }
        printf(")");
        block->print();
    }
};

ASTNode* literalNode(Token valueToken);
ASTNode* identifierNode(Token identifierToken);
ASTNode* typeNode(Token identifierToken);
ASTNode* typeNode(Type* type, Token fakeToken);
ASTNode* unaryNode(Token opToken, ASTNode* operand);
ASTNode* binaryNode(Token opToken, ASTNode* left, ASTNode* right);
ASTNode* ternaryNode(Token opToken, ASTNode* operand1, ASTNode* operand2, ASTNode* operand3);
ASTNode* blockNode(Token colonToken, vector<ASTNode*> statements, uint8_t depth);
ASTNode* ifNode(Token opToken, ASTNode* condition, ASTNode* trueBlock, ASTNode* falseBlock);
ASTNode* whileNode(Token whileToken, ASTNode* condition, ASTNode* block);

bool compile(const char* source, Chunk* chunk, StringDeduplicator& stringDeduplicator);

#endif