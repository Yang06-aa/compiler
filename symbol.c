#include "symbol.h"
#include <stdio.h>
#include <string.h>

void initSymbolTable(SymbolTable* st) {
    st->count = 0;
    st->currentScope = 0;
    st->scopeDepth = 0;
    st->scopeStart[0] = 0;
    st->currentFunc[0] = '\0';
}

int pushScope(SymbolTable* st) {
    if (st->scopeDepth >= MAX_SCOPE_DEPTH - 1) {
        fprintf(stderr, "\n作用域嵌套过深\n");
        return 0;
    }
    st->scopeDepth++;
    st->currentScope = st->scopeDepth;
    st->scopeStart[st->scopeDepth] = st->count;
    return 1;
}

int popScope(SymbolTable* st) {
    if (st->scopeDepth <= 0) {
        return 0;
    }
    st->scopeDepth--;
    st->currentScope = st->scopeDepth;
    return 1;
}

int addSymbol(SymbolTable* st, const char* name, SymKind kind, int line) {
    // 只在当前作用域范围内检查重复
    int start = st->scopeStart[st->scopeDepth];
    for (int i = start; i < st->count; i++) {
        if (strcmp(st->symbols[i].name, name) == 0) {
            return 0;
        }
    }
    if (st->count >= MAX_SYMBOLS) {
        fprintf(stderr, "\n符号表已满\n");
        return 0;
    }
    Symbol* sym = &st->symbols[st->count++];
    strncpy(sym->name, name, MAX_NAME_LEN - 1);
    sym->name[MAX_NAME_LEN - 1] = '\0';
    sym->kind = kind;
    sym->declared = 1;
    sym->initialized = 0;
    sym->line = line;
    sym->scopeLevel = st->currentScope;
    sym->isArray = 0;
    sym->arraySize = 0;
    sym->paramCount = 0;
    strncpy(sym->funcName, st->currentFunc, MAX_NAME_LEN - 1);
    sym->funcName[MAX_NAME_LEN - 1] = '\0';
    return 1;
}

Symbol* findSymbol(SymbolTable* st, const char* name) {
    // 从后向前搜索，返回最近添加的同名符号
    for (int i = st->count - 1; i >= 0; i--) {
        if (strcmp(st->symbols[i].name, name) == 0) {
            return &st->symbols[i];
        }
    }
    return NULL;
}

Symbol* findSymbolInCurrentScope(SymbolTable* st, const char* name) {
    int start = st->scopeStart[st->scopeDepth];
    for (int i = start; i < st->count; i++) {
        if (strcmp(st->symbols[i].name, name) == 0) {
            return &st->symbols[i];
        }
    }
    return NULL;
}

void setCurrentFunc(SymbolTable* st, const char* funcName) {
    strncpy(st->currentFunc, funcName, MAX_NAME_LEN - 1);
    st->currentFunc[MAX_NAME_LEN - 1] = '\0';
}

void printSymbolTable(SymbolTable* st) {
    printf("\n===== 符号表 =====\n");
    printf("%-22s %-10s %-10s %s\n", "名称", "类型", "作用域", "行号");
    printf("------------------------------------------\n");
    for (int i = 0; i < st->count; i++) {
        const char* kindStr;
        switch (st->symbols[i].kind) {
            case SYM_VAR:   kindStr = "变量"; break;
            case SYM_FUNC:  kindStr = "函数"; break;
            case SYM_PARAM: kindStr = "参数"; break;
            case SYM_ARRAY: kindStr = "数组"; break;
            default:        kindStr = "未知"; break;
        }
        const char* scopeStr = st->symbols[i].funcName[0] ?
            st->symbols[i].funcName : "全局";
        if (st->symbols[i].isArray) {
            printf("%-22s %-10s %-10s %d  [%d]\n",
                   st->symbols[i].name, kindStr, scopeStr,
                   st->symbols[i].line, st->symbols[i].arraySize);
        } else {
            printf("%-22s %-10s %-10s %d\n",
                   st->symbols[i].name, kindStr, scopeStr,
                   st->symbols[i].line);
        }
    }
    printf("\n");
}
