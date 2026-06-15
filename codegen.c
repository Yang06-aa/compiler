#include "codegen.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

CodeGenerator* initCodeGenerator(SymbolTable* symTable) {
    CodeGenerator* cg = (CodeGenerator*)malloc(sizeof(CodeGenerator));
    cg->count = 0;
    cg->labelCounter = 0;
    cg->tempCounter = 0;
    cg->symTable = symTable;
    cg->currentFunc[0] = '\0';
    return cg;
}

int newLabel(CodeGenerator* cg) {
    return cg->labelCounter++;
}

void emit(CodeGenerator* cg, const char* instr, const char* op1,
          const char* op2, const char* comment) {
    if (cg->count >= MAX_CODE) return;
    AssemblyLine* line = &cg->code[cg->count++];
    strncpy(line->instr, instr, 31);
    line->instr[31] = '\0';
    if (op1) { strncpy(line->op1, op1, 31); }
    else { line->op1[0] = '\0'; }
    if (op2) { strncpy(line->op2, op2, 31); }
    else { line->op2[0] = '\0'; }
    if (comment) { strncpy(line->comment, comment, 63); }
    else { line->comment[0] = '\0'; }
}

void printAssembly(CodeGenerator* cg) {
    printf("\n===== Assembly Code =====\n");
    for (int i = 0; i < cg->count; i++) {
        AssemblyLine* line = &cg->code[i];
        char* instr = line->instr;
        if ((instr[0] == 'L' && strlen(instr) > 1 &&
             instr[1] >= '0' && instr[1] <= '9') ||
            (instr[0] == '_')) {
            printf("%s:\n", line->instr);
        } else if (strcmp(instr, "DEFLABEL") == 0) {
            printf("%s:\n", line->op1);
        } else {
            printf("  %-8s", line->instr);
            if (line->op1[0]) {
                printf(" %s", line->op1);
                if (line->op2[0]) { printf(", %s", line->op2); }
            }
            if (line->comment[0]) { printf("\t; %s", line->comment); }
            printf("\n");
        }
    }
    printf("\n");
}

void freeCodeGenerator(CodeGenerator* cg) { free(cg); }

void resolveVarName(char* buf, int bufsize, CodeGenerator* cg, const char* varName) {
    Symbol* best = NULL;
    for (int i = cg->symTable->count - 1; i >= 0; i--) {
        Symbol* s = &cg->symTable->symbols[i];
        if (strcmp(s->name, varName) != 0) continue;
        if (s->scopeLevel == 0) {
            if (!best) best = s;
            continue;
        }
        if (strcmp(s->funcName, cg->currentFunc) == 0) {
            best = s;
            break;
        }
    }
    if (!best) {
        snprintf(buf, bufsize, "var_%s", varName);
        return;
    }
    if (best->scopeLevel == 0) {
        snprintf(buf, bufsize, "g_%s", varName);
    } else if (best->kind == SYM_PARAM) {
        snprintf(buf, bufsize, "p_%s_%s", best->funcName, varName);
    } else {
        snprintf(buf, bufsize, "l_%s_%s", best->funcName, varName);
    }
}

void resolveArrName(char* buf, int bufsize, CodeGenerator* cg, const char* arrName) {
    resolveVarName(buf, bufsize, cg, arrName);
}

void genCode(CodeGenerator* cg, ASTNode* node) {
    if (!node || node->type == AST_EMPTY) return;
    switch (node->type) {
        case AST_PROGRAM: genProgram(cg, node); break;
        case AST_FUNC_DECL: genFuncDecl(cg, node); break;
        case AST_MAIN_DECL: genMainDecl(cg, node); break;
        case AST_FUNC_BODY: genFuncBody(cg, node); break;
        case AST_DECL_LIST: genDeclarationList(cg, node); break;
        case AST_DECL_STAT: {
            for (int i = 0; i < node->childCount; i++) {
                ASTNode* child = node->children[i];
                if (child->type == AST_TERMINAL && child->token.type == TOKEN_ID) {
                    Symbol* sym = findSymbol(cg->symTable, child->token.lexeme);
                    if (sym && sym->isArray) {
                        char arrName[64];
                        resolveArrName(arrName, sizeof(arrName), cg, child->token.lexeme);
                        char sizeStr[16];
                        snprintf(sizeStr, sizeof(sizeStr), "%d", sym->arraySize);
                        emit(cg, "ARRAY", arrName, sizeStr, "数组声明");
                    } else {
                        emit(cg, "ENTER", NULL, NULL, "变量声明");
                    }
                    if (i + 1 < node->childCount && node->children[i+1]->type == AST_DECL_INIT) {
                        ASTNode* initNode = node->children[i+1];
                        if (initNode->childCount > 0) {
                            char varName[64];
                            resolveVarName(varName, sizeof(varName), cg, child->token.lexeme);
                            genCode(cg, initNode->children[0]);
                            emit(cg, "STO", varName, NULL, "变量初始化");
                        }
                    }
                }
            }
            break;
        }
        case AST_STMT_LIST: genStatementList(cg, node); break;
        case AST_IF_STMT: genIfStat(cg, node); break;
        case AST_WHILE_STMT: genWhileStat(cg, node); break;
        case AST_DO_WHILE_STMT: genDoWhileStat(cg, node); break;
        case AST_SWITCH_STMT: genSwitchStat(cg, node); break;
        case AST_FOR_STMT: genForStat(cg, node); break;
        case AST_COMPOUND_STMT: genCompoundStat(cg, node); break;
        case AST_WRITE_STMT: genWriteStat(cg, node); break;
        case AST_READ_STMT: genReadStat(cg, node); break;
        case AST_RETURN_STMT: genReturnStat(cg, node); break;
        case AST_EXPR_STMT:
            if (node->childCount > 0) genCode(cg, node->children[0]);
            break;
        case AST_ASSIGN_EXPR: genAssignExpr(cg, node); break;
        case AST_BOOL_EXPR: genBoolExpr(cg, node); break;
        case AST_ADDITIVE_EXPR: genAdditiveExpr(cg, node); break;
        case AST_TERM_EXPR: genTerm(cg, node); break;
        case AST_FACTOR_EXPR: genFactor(cg, node); break;
        case AST_FUNC_CALL: genFuncCall(cg, node); break;
        case AST_ARRAY_ACCESS: genArrayAccess(cg, node); break;
        default:
            for (int i = 0; i < node->childCount; i++)
                genCode(cg, node->children[i]);
            break;
    }
}

void genProgram(CodeGenerator* cg, ASTNode* node) {
    emit(cg, "ENTER", NULL, NULL, "程序入口");
    cg->currentFunc[0] = '\0';
    for (int i = 0; i < node->childCount; i++) {
        ASTNode* child = node->children[i];
        if (child->type == AST_DECL_STAT) {
            genCode(cg, child);
        } else if (child->type == AST_MAIN_DECL) {
            break;
        }
    }
    for (int i = 0; i < node->childCount; i++) {
        ASTNode* child = node->children[i];
        if (child->type == AST_MAIN_DECL) {
            strncpy(cg->currentFunc, "main", sizeof(cg->currentFunc) - 1);
            genMainDecl(cg, child);
        }
    }
    emit(cg, "STOP", NULL, NULL, "程序结束");
    for (int i = 0; i < node->childCount; i++) {
        ASTNode* child = node->children[i];
        if (child->type == AST_FUNC_DECL) {
            genFuncDecl(cg, child);
        }
    }
}

void genFuncDecl(CodeGenerator* cg, ASTNode* node) {
    if (node->childCount < 2) return;
    ASTNode* nameNode = node->children[0];
    if (nameNode->type != AST_TERMINAL) return;
    char funcName[64];
    strncpy(funcName, nameNode->token.lexeme, sizeof(funcName) - 1);
    funcName[sizeof(funcName) - 1] = '\0';
    strncpy(cg->currentFunc, funcName, sizeof(cg->currentFunc) - 1);
    char labelStr[64];
    snprintf(labelStr, sizeof(labelStr), "_func_%s", funcName);
    emit(cg, "DEFLABEL", labelStr, NULL, "函数入口");
    ASTNode* body = node->children[node->childCount - 1];
    genFuncBody(cg, body);
    emit(cg, "LOADI", "0", NULL, "默认返回值");
    emit(cg, "RET", NULL, NULL, "函数返回");
    cg->currentFunc[0] = '\0';
}

void genMainDecl(CodeGenerator* cg, ASTNode* node) {
    for (int i = 0; i < node->childCount; i++)
        genCode(cg, node->children[i]);
}

void genFuncBody(CodeGenerator* cg, ASTNode* node) {
    for (int i = 0; i < node->childCount; i++)
        genCode(cg, node->children[i]);
}

void genDeclarationList(CodeGenerator* cg, ASTNode* node) {
    for (int i = 0; i < node->childCount; i++)
        genCode(cg, node->children[i]);
}

void genStatementList(CodeGenerator* cg, ASTNode* node) {
    for (int i = 0; i < node->childCount; i++)
        genCode(cg, node->children[i]);
}

void genStatement(CodeGenerator* cg, ASTNode* node) {
    genCode(cg, node);
}

void genIfStat(CodeGenerator* cg, ASTNode* node) {
    if (node->childCount < 2) return;
    int labelElse = newLabel(cg);
    int labelEnd = newLabel(cg);
    genCode(cg, node->children[0]);
    char labelElseStr[16], labelEndStr[16];
    snprintf(labelElseStr, sizeof(labelElseStr), "L%d", labelElse);
    emit(cg, "BRF", labelElseStr, NULL, "条件假则跳转");
    genCode(cg, node->children[1]);
    if (node->childCount > 2) {
        snprintf(labelEndStr, sizeof(labelEndStr), "L%d", labelEnd);
        emit(cg, "BR", labelEndStr, NULL, "跳过else分支");
    }
    char labelStr[16];
    snprintf(labelStr, sizeof(labelStr), "L%d", labelElse);
    emit(cg, labelStr, NULL, NULL, "else分支");
    if (node->childCount > 2) {
        genCode(cg, node->children[2]);
        snprintf(labelStr, sizeof(labelStr), "L%d", labelEnd);
        emit(cg, labelStr, NULL, NULL, "if结束");
    }
}

void genWhileStat(CodeGenerator* cg, ASTNode* node) {
    if (node->childCount < 2) return;
    int labelStart = newLabel(cg);
    int labelEnd = newLabel(cg);
    char startStr[16], endStr[16];
    snprintf(startStr, sizeof(startStr), "L%d", labelStart);
    snprintf(endStr, sizeof(endStr), "L%d", labelEnd);
    emit(cg, startStr, NULL, NULL, "循环开始");
    genCode(cg, node->children[0]);
    emit(cg, "BRF", endStr, NULL, "条件假则退出循环");
    genCode(cg, node->children[1]);
    emit(cg, "BR", startStr, NULL, "跳转到条件判断");
    emit(cg, endStr, NULL, NULL, "循环结束");
}

void genDoWhileStat(CodeGenerator* cg, ASTNode* node) {
    if (node->childCount < 2) return;
    int labelStart = newLabel(cg);
    int labelEnd = newLabel(cg);
    char startStr[16], endStr[16];
    snprintf(startStr, sizeof(startStr), "L%d", labelStart);
    snprintf(endStr, sizeof(endStr), "L%d", labelEnd);
    emit(cg, startStr, NULL, NULL, "do-while开始");
    genCode(cg, node->children[0]);
    genCode(cg, node->children[1]);
    emit(cg, "BRF", endStr, NULL, "条件假则退出循环");
    emit(cg, "BR", startStr, NULL, "跳转到循环开始");
    emit(cg, endStr, NULL, NULL, "do-while结束");
}

void genSwitchStat(CodeGenerator* cg, ASTNode* node) {
    if (node->childCount < 2) return;
    int labelEnd = newLabel(cg);
    char endStr[16];
    snprintf(endStr, sizeof(endStr), "L%d", labelEnd);

    emit(cg, "ENTER", NULL, NULL, "switch临时变量");
    genCode(cg, node->children[0]);
    emit(cg, "STO", "_switch_val", NULL, "保存switch值");

    int caseCount = 0;
    int caseLabels[32];
    int caseValues[32];
    for (int i = 1; i < node->childCount; i++) {
        ASTNode* child = node->children[i];
        if (child->type == AST_TERMINAL && strcmp(child->name, "case") == 0
            && child->token.type == TOKEN_NUM) {
            if (caseCount < 32) {
                caseLabels[caseCount] = newLabel(cg);
                caseValues[caseCount] = child->token.intValue;
                caseCount++;
            }
        }
    }

    int caseIdx = 0;
    for (int i = 1; i < node->childCount; i++) {
        ASTNode* child = node->children[i];
        if (child->type == AST_TERMINAL && strcmp(child->name, "case") == 0) {
            if (caseIdx < caseCount) {
                emit(cg, "LOAD", "_switch_val", NULL, "加载switch值");
                char valStr[16];
                snprintf(valStr, sizeof(valStr), "%d", caseValues[caseIdx]);
                emit(cg, "LOADI", valStr, NULL, "case常量值");
                emit(cg, "EQ", NULL, NULL, "比较");
                char caseStr[16];
                snprintf(caseStr, sizeof(caseStr), "L%d", caseLabels[caseIdx]);
                emit(cg, "BRF", caseStr, NULL, "不匹配则跳过");
                int j = i + 1;
                while (j < node->childCount &&
                       !(node->children[j]->type == AST_TERMINAL &&
                         (strcmp(node->children[j]->name, "case") == 0 ||
                          strcmp(node->children[j]->name, "default") == 0))) {
                    genCode(cg, node->children[j]);
                    j++;
                }
                emit(cg, "BR", endStr, NULL, "break跳出");
                snprintf(caseStr, sizeof(caseStr), "L%d", caseLabels[caseIdx]);
                emit(cg, caseStr, NULL, NULL, "case分支");
                caseIdx++;
                i = j - 1;
            }
        } else if (child->type == AST_TERMINAL && strcmp(child->name, "default") == 0) {
            int j = i + 1;
            while (j < node->childCount &&
                   !(node->children[j]->type == AST_TERMINAL &&
                     (strcmp(node->children[j]->name, "case") == 0 ||
                      strcmp(node->children[j]->name, "default") == 0))) {
                genCode(cg, node->children[j]);
                j++;
            }
            i = j - 1;
        }
    }

    emit(cg, endStr, NULL, NULL, "switch结束");
}

void genWriteStat(CodeGenerator* cg, ASTNode* node) {
    if (node->childCount < 1) return;
    genCode(cg, node->children[0]);
    emit(cg, "OUT", NULL, NULL, "输出");
}

void genReadStat(CodeGenerator* cg, ASTNode* node) {
    if (node->childCount < 1 || node->children[0]->type != AST_TERMINAL) return;
    if (findSymbol(cg->symTable, node->children[0]->token.lexeme) == NULL) return;
    emit(cg, "IN", NULL, NULL, "输入");
    char varName[64];
    resolveVarName(varName, sizeof(varName), cg, node->children[0]->token.lexeme);
    emit(cg, "STO", varName, NULL, "存储");
}

void genReturnStat(CodeGenerator* cg, ASTNode* node) {
    if (node->childCount > 0) {
        genCode(cg, node->children[0]);
    } else {
        emit(cg, "LOADI", "0", NULL, "无返回值");
    }
    emit(cg, "RET", NULL, NULL, "返回");
}

void genAssignExpr(CodeGenerator* cg, ASTNode* node) {
    if (node->childCount < 2) return;
    ASTNode* lhs = node->children[0];
    if (lhs->type == AST_ARRAY_ACCESS) {
        if (lhs->childCount < 2) return;
        genCode(cg, lhs->children[1]);
        genCode(cg, node->children[1]);
        char arrName[64];
        resolveArrName(arrName, sizeof(arrName), cg, lhs->children[0]->token.lexeme);
        emit(cg, "ASTO", arrName, NULL, "数组赋值");
        return;
    }
    if (node->children[0]->type != AST_TERMINAL) return;
    if (findSymbol(cg->symTable, node->children[0]->token.lexeme) == NULL) return;
    genCode(cg, node->children[1]);
    char varName[64];
    resolveVarName(varName, sizeof(varName), cg, node->children[0]->token.lexeme);
    emit(cg, "STO", varName, NULL, "赋值");
}

void genBoolExpr(CodeGenerator* cg, ASTNode* node) {
    if (node->childCount == 0) return;
    if (node->childCount == 1) {
        genCode(cg, node->children[0]);
    } else if (node->childCount >= 3) {
        genCode(cg, node->children[0]);
        genCode(cg, node->children[2]);
        if (node->children[1] && node->children[1]->type == AST_TERMINAL) {
            char* op = node->children[1]->token.lexeme;
            if (strcmp(op, ">") == 0) emit(cg, "GT", NULL, NULL, ">");
            else if (strcmp(op, "<") == 0) emit(cg, "LES", NULL, NULL, "<");
            else if (strcmp(op, ">=") == 0) emit(cg, "GE", NULL, NULL, ">=");
            else if (strcmp(op, "<=") == 0) emit(cg, "LE", NULL, NULL, "<=");
            else if (strcmp(op, "==") == 0) emit(cg, "EQ", NULL, NULL, "==");
            else if (strcmp(op, "!=") == 0) emit(cg, "NOTEQ", NULL, NULL, "!=");
        }
    }
}

void genAdditiveExpr(CodeGenerator* cg, ASTNode* node) {
    if (node->childCount == 0) return;
    genCode(cg, node->children[0]);
    int i = 1;
    while (i + 1 < node->childCount) {
        if (!node->children[i] || node->children[i]->type != AST_TERMINAL) { i++; continue; }
        char* op = node->children[i]->token.lexeme;
        i++;
        genCode(cg, node->children[i]);
        i++;
        if (strcmp(op, "+") == 0) emit(cg, "ADD", NULL, NULL, "+");
        else if (strcmp(op, "-") == 0) emit(cg, "SUB", NULL, NULL, "-");
    }
}

void genTerm(CodeGenerator* cg, ASTNode* node) {
    if (node->childCount == 0) return;
    genCode(cg, node->children[0]);
    int i = 1;
    while (i < node->childCount) {
        char* op = node->children[i]->token.lexeme;
        i++;
        genCode(cg, node->children[i]);
        i++;
        if (strcmp(op, "*") == 0) emit(cg, "MULT", NULL, NULL, "*");
        else if (strcmp(op, "/") == 0) emit(cg, "DIV", NULL, NULL, "/");
    }
}

void genFactor(CodeGenerator* cg, ASTNode* node) {
    if (node->childCount == 0) return;
    if (node->childCount == 1) {
        ASTNode* child = node->children[0];
        if (child->type == AST_TERMINAL) {
            if (child->token.type == TOKEN_NUM) {
                char numStr[16];
                snprintf(numStr, sizeof(numStr), "%d", child->token.intValue);
                emit(cg, "LOADI", numStr, NULL, "常量");
            } else if (child->token.type == TOKEN_ID) {
                if (findSymbol(cg->symTable, child->token.lexeme) == NULL) return;
                char varName[64];
                resolveVarName(varName, sizeof(varName), cg, child->token.lexeme);
                emit(cg, "LOAD", varName, NULL, "变量");
            }
        } else {
            genCode(cg, child);
        }
    }
}

void genForStat(CodeGenerator* cg, ASTNode* node) {
    if (node->childCount < 3) return;
    int labelStart = newLabel(cg);
    int labelEnd = newLabel(cg);
    char varName[64] = "";
    if (node->children[0]->type == AST_TERMINAL) {
        resolveVarName(varName, sizeof(varName), cg, node->children[0]->token.lexeme);
        if (findSymbol(cg->symTable, node->children[0]->token.lexeme) == NULL) return;
    }
    emit(cg, "LOADI", "0", NULL, "for变量初始化");
    emit(cg, "STO", varName, NULL, "for循环存储");
    char startStr[16], endStr[16];
    snprintf(startStr, sizeof(startStr), "L%d", labelStart);
    snprintf(endStr, sizeof(endStr), "L%d", labelEnd);
    emit(cg, startStr, NULL, NULL, "for循环开始");
    emit(cg, "LOAD", varName, NULL, "for加载变量");
    genCode(cg, node->children[1]);
    emit(cg, "LES", NULL, NULL, "for条件判断");
    emit(cg, "BRF", endStr, NULL, "for退出循环");
    genCode(cg, node->children[2]);
    emit(cg, "LOAD", varName, NULL, "for加载变量");
    emit(cg, "LOADI", "1", NULL, "for常量1");
    emit(cg, "ADD", NULL, NULL, "for循环i自增");
    emit(cg, "STO", varName, NULL, "for循环i=i+1");
    emit(cg, "BR", startStr, NULL, "for跳转条件判断");
    emit(cg, endStr, NULL, NULL, "for循环结束");
}

void genCompoundStat(CodeGenerator* cg, ASTNode* node) {
    for (int i = 0; i < node->childCount; i++)
        genCode(cg, node->children[i]);
}

void genFuncCall(CodeGenerator* cg, ASTNode* node) {
    if (node->childCount < 1) return;
    if (node->children[0]->type != AST_TERMINAL) return;
    char funcName[64];
    strncpy(funcName, node->children[0]->token.lexeme, sizeof(funcName) - 1);
    funcName[sizeof(funcName) - 1] = '\0';
    Symbol* funcSym = findSymbol(cg->symTable, funcName);
    if (!funcSym) {
        fprintf(stderr, "Error: call-undeclared-func %s\n", funcName);
        return;
    }
    if (node->childCount > 1) {
        ASTNode* argListNode = node->children[1];
        for (int i = 0; i < argListNode->childCount; i++) {
            genCode(cg, argListNode->children[i]);
        }
        int paramCount = 0;
        Symbol* params[32];
        for (int s = 0; s < cg->symTable->count && paramCount < 32; s++) {
            Symbol* sym = &cg->symTable->symbols[s];
            if (sym->kind == SYM_PARAM && strcmp(sym->funcName, funcName) == 0) {
                params[paramCount++] = sym;
            }
        }
        for (int i = paramCount - 1; i >= 0; i--) {
            char paramVar[64];
            snprintf(paramVar, sizeof(paramVar), "p_%s_%s", funcName, params[i]->name);
            emit(cg, "STO", paramVar, NULL, "传递参数");
        }
    }
    char labelStr[64];
    snprintf(labelStr, sizeof(labelStr), "_func_%s", funcName);
    emit(cg, "CALL", labelStr, NULL, "调用函数");
}

void genArrayAccess(CodeGenerator* cg, ASTNode* node) {
    if (node->childCount < 2) return;
    if (node->children[0]->type != AST_TERMINAL) return;
    char arrName[64];
    resolveArrName(arrName, sizeof(arrName), cg, node->children[0]->token.lexeme);
    genCode(cg, node->children[1]);
    emit(cg, "ALOAD", arrName, NULL, "数组加载");
}
