#ifndef wolf_compiler_h
#define wolf_compiler_h

#include "wolf_chunk.h"
#include "wolf_scanner.h"

extern vector<NativeCallable> nativeCallables;
extern vector<Object*> compilerObjects;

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
    AST_ACCESS,
    AST_SHORT_CIRCUIT,
    AST_CALL,
    AST_INITIALIZER,
    AST_VAR_DEC,
    AST_BLOCK,
    AST_FUNC,
    AST_IF,
    AST_WHILE,
    AST_FOR_IN_RANGE,
    AST_CLASS_OR_STRUCT,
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

struct AccessNode: ASTNode {
    ASTNode* left;
    ASTNode* right;

    AccessNode(Token newToken, Type* newReturnType, ASTNode* newLeft, ASTNode* newRight) {
        nodeType = AST_ACCESS;
        token = newToken;
        returnType = newReturnType;
        left = newLeft;
        right = newRight;
    }

    ASTNode* duplicate() {
        return new AccessNode(
            token,
            returnType,
            left->duplicate(),
            right->duplicate()
        );
    }

    void print() {
        printf("(");
        left->print();
        printf(".");
        right->print();
        printf(")");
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

struct InitializerNode: ASTNode {
    ASTNode* classNode;
    vector<ASTNode*> args;

    InitializerNode(Token newToken, Type* newReturnType, ASTNode* newClass, vector<ASTNode*> newArgs) {
        nodeType = AST_INITIALIZER;
        token = newToken;
        returnType = newReturnType;
        classNode = newClass;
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
            classNode->duplicate(),
            newArgs
        );
    }

    void print() {
        printf("( ");
        classNode->print();
        printf(".new(");
        for(int i = 0; i < args.size(); i++) {
            args[i]->print();

            if(i < args.size() - 1) {
                printf(", ");
            }
        }
        printf(") )");
    }
};

struct VarDecNode: ASTNode {
    ASTNode* typeNode;
    ASTNode* nameNode;
    ASTNode* initializerNode;

    VarDecNode(Token newToken, Type* newReturnType, ASTNode* newTypeNode, ASTNode* newNameNode,
                ASTNode* newInitializerNode) {
        nodeType = AST_VAR_DEC;
        token = newToken;
        returnType = newReturnType;
        typeNode = newTypeNode;
        nameNode = newNameNode;
        initializerNode = newInitializerNode;
    }

    ASTNode* duplicate() {
        return new VarDecNode(
            token,
            returnType,
            typeNode->duplicate(),
            nameNode->duplicate(),
            initializerNode->duplicate()
        );
    }

    void print() {
        typeNode->print();
        printf(" ");
        nameNode->print();
        if(initializerNode != nullptr) {
            printf(" = ");
            initializerNode->print();
        }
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
        if(nameNode != nullptr) {
            printf(" ");
            nameNode->print();
        }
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

struct ClassOrStructNode: ASTNode {
    ASTNode* nameNode;
    vector<ASTNode*> members;

    ClassOrStructNode(Token newToken, Type* newReturnType, ASTNode* newNameNode, 
            vector<ASTNode*> newMembers) {
        nodeType = AST_CLASS_OR_STRUCT;
        token = newToken;
        nameNode = newNameNode;
        members = newMembers;
    }

    ASTNode* duplicate() {
        vector<ASTNode*> duplicateMembers = {};

        for(int i = 0; i < members.size(); i++) {
            duplicateMembers.push_back(members[i]->duplicate());
        }

        return new ClassOrStructNode(
            token,
            returnType,
            nameNode->duplicate(),
            duplicateMembers
        );
    }

    void print() {
        if(token.type == TOKEN_CLASS) {
            printf("class ");
        }
        else {
            printf("struct ");
        }
        nameNode->print();
        printf(":\n");
        for(int i = 0; i < members.size(); i++) {
            printf("\t");
            members[i]->print();
            printf("\n");
        }
        printf("end\n");
    }
};

ASTNode* literalNode(Token valueToken);
ASTNode* identifierNode(Token identifierToken);
ASTNode* typeNode(Token identifierToken);
ASTNode* typeNode(Type* type, Token fakeToken);
ASTNode* unaryNode(Token opToken, ASTNode* operand);
ASTNode* binaryNode(Token opToken, ASTNode* left, ASTNode* right);
ASTNode* blockNode(Token colonToken, vector<ASTNode*> statements, uint8_t depth);
ASTNode* ifNode(Token opToken, ASTNode* condition, ASTNode* trueBlock, ASTNode* falseBlock);
ASTNode* whileNode(Token whileToken, ASTNode* condition, ASTNode* block);

bool compile(const char* source, Chunk* chunk, StringDeduplicator& stringDeduplicator);

#endif