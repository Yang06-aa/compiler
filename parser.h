#ifndef PARSER_H
#define PARSER_H

#include "lexer.h"
#include "symbol.h"

typedef enum {
    AST_PROGRAM,
    AST_FUNC_DECL,
    AST_MAIN_DECL,
    AST_FUNC_BODY,
    AST_DECL_LIST,
    AST_DECL_STAT,
    AST_DECL_INIT,      // 带初始化的声明
    AST_PARAM_LIST,     // 函数参数列表
    AST_STMT_LIST,
    AST_IF_STMT,
    AST_WHILE_STMT,
    AST_DO_WHILE_STMT,  // do-while 语句
    AST_SWITCH_STMT,    // switch 语句
    AST_FOR_STMT,
    AST_WRITE_STMT,
    AST_READ_STMT,
    AST_RETURN_STMT,    // return 语句
    AST_COMPOUND_STMT,
    AST_EXPR_STMT,
    AST_ASSIGN_EXPR,
    AST_BOOL_EXPR,
    AST_ADDITIVE_EXPR,
    AST_TERM_EXPR,
    AST_FACTOR_EXPR,
    AST_FUNC_CALL,      // 函数调用
    AST_ARRAY_ACCESS,   // 数组访问
    AST_TERMINAL,       // 叶子结点（词法单元）
    AST_EMPTY           // ε
} ASTNodeType;

typedef struct ASTNode {
    ASTNodeType type;
    char name[32];           // 结点名称
    Token token;             // 关联的token（仅终端节点使用）
    int line;                // 源文件行号
    int childCount;
    int childCapacity;
    struct ASTNode** children;
} ASTNode;

typedef struct {
    Lexer* lexer;
    int tokenIndex;          // 当前token位置
    ASTNode* root;           // AST根节点
    int hasError;            // 是否有语法错误
    SymbolTable symTable;    // 符号表
} Parser;

// 创建AST节点
ASTNode* createASTNode(ASTNodeType type, const char* name, int line);

// 创建终端节点
ASTNode* createTerminalNode(Token token);

// 创建ε节点
ASTNode* createEmptyNode(void);

// 添加子节点
void addChild(ASTNode* parent, ASTNode* child);

// 释放AST
void freeAST(ASTNode* node);

// 打印AST
void printASTNode(ASTNode* node, int depth);

// 初始化解析器
Parser* initParser(Lexer* lexer);

// 解析入口
ASTNode* parse(Parser* parser);

// 各语法分析函数
ASTNode* parseProgram(Parser* parser);
ASTNode* parseFunDeclaration(Parser* parser);
ASTNode* parseMainDeclaration(Parser* parser);
ASTNode* parseParamList(Parser* parser);
ASTNode* parseFunBody(Parser* parser);
ASTNode* parseDeclarationList(Parser* parser);
ASTNode* parseDeclarationStat(Parser* parser);
ASTNode* parseStatementList(Parser* parser);
ASTNode* parseStatement(Parser* parser);
ASTNode* parseIfStat(Parser* parser);
ASTNode* parseWhileStat(Parser* parser);
ASTNode* parseDoWhileStat(Parser* parser);
ASTNode* parseSwitchStat(Parser* parser);
ASTNode* parseForStat(Parser* parser);
ASTNode* parseWriteStat(Parser* parser);
ASTNode* parseReadStat(Parser* parser);
ASTNode* parseReturnStat(Parser* parser);
ASTNode* parseCompoundStat(Parser* parser);
ASTNode* parseExpressionStat(Parser* parser);
ASTNode* parseExpression(Parser* parser);
ASTNode* parseBoolExpr(Parser* parser);
ASTNode* parseAdditiveExpr(Parser* parser);
ASTNode* parseTerm(Parser* parser);
ASTNode* parseFactor(Parser* parser);
ASTNode* parseArgList(Parser* parser);

// 辅助函数
Token currentToken(Parser* parser);
Token advanceToken(Parser* parser);
int matchToken(Parser* parser, TokenType type, const char* lexeme);
int expectToken(Parser* parser, TokenType type, const char* lexeme);
void reportParseError(Parser* parser, int line, const char* msg);

// 释放解析器
void freeParser(Parser* parser);

#endif
