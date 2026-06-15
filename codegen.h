#ifndef CODEGEN_H
#define CODEGEN_H

#include "parser.h"
#include "symbol.h"

#define MAX_CODE 2048
#define MAX_LABEL 128

typedef struct {
    char instr[32];    // 指令
    char op1[32];      // 操作数1
    char op2[32];      // 操作数2
    char comment[64];  // 注释
} AssemblyLine;

typedef struct {
    AssemblyLine code[MAX_CODE];
    int count;
    int labelCounter;
    int tempCounter;
    SymbolTable* symTable;
    char currentFunc[64];  // 当前正在生成代码的函数名
} CodeGenerator;

CodeGenerator* initCodeGenerator(SymbolTable* symTable);
void genCode(CodeGenerator* cg, ASTNode* node);
void genProgram(CodeGenerator* cg, ASTNode* node);
void genFuncDecl(CodeGenerator* cg, ASTNode* node);
void genMainDecl(CodeGenerator* cg, ASTNode* node);
void genFuncBody(CodeGenerator* cg, ASTNode* node);
void genDeclarationList(CodeGenerator* cg, ASTNode* node);
void genStatementList(CodeGenerator* cg, ASTNode* node);
void genStatement(CodeGenerator* cg, ASTNode* node);
void genIfStat(CodeGenerator* cg, ASTNode* node);
void genWhileStat(CodeGenerator* cg, ASTNode* node);
void genDoWhileStat(CodeGenerator* cg, ASTNode* node);
void genSwitchStat(CodeGenerator* cg, ASTNode* node);
void genWriteStat(CodeGenerator* cg, ASTNode* node);
void genReadStat(CodeGenerator* cg, ASTNode* node);
void genReturnStat(CodeGenerator* cg, ASTNode* node);
void genAssignExpr(CodeGenerator* cg, ASTNode* node);
void genBoolExpr(CodeGenerator* cg, ASTNode* node);
void genAdditiveExpr(CodeGenerator* cg, ASTNode* node);
void genTerm(CodeGenerator* cg, ASTNode* node);
void genFactor(CodeGenerator* cg, ASTNode* node);
void genForStat(CodeGenerator* cg, ASTNode* node);
void genCompoundStat(CodeGenerator* cg, ASTNode* node);
void genFuncCall(CodeGenerator* cg, ASTNode* node);
void genArrayAccess(CodeGenerator* cg, ASTNode* node);

// 辅助函数
void resolveVarName(char* buf, int bufsize, CodeGenerator* cg, const char* varName);
void resolveArrName(char* buf, int bufsize, CodeGenerator* cg, const char* arrName);
int newLabel(CodeGenerator* cg);
void emit(CodeGenerator* cg, const char* instr, const char* op1, const char* op2, const char* comment);
void printAssembly(CodeGenerator* cg);
void freeCodeGenerator(CodeGenerator* cg);

#endif
