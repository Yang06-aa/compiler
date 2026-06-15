#ifndef SYMBOL_H
#define SYMBOL_H

#define MAX_SYMBOLS 512
#define MAX_NAME_LEN 64
#define MAX_SCOPE_DEPTH 32

typedef enum {
    SYM_VAR,      // 变量
    SYM_FUNC,     // 函数
    SYM_PARAM,    // 函数参数
    SYM_ARRAY     // 数组
} SymKind;

typedef struct {
    char name[MAX_NAME_LEN];
    SymKind kind;
    int declared;      // 是否已声明
    int initialized;   // 是否已初始化
    int line;          // 声明行号
    int scopeLevel;    // 作用域层级：0=全局, 1=函数参数, 2=函数局部
    // 数组相关
    int isArray;
    int arraySize;
    // 函数相关
    int paramCount;
    char funcName[MAX_NAME_LEN]; // 所属函数名（局部变量用）
} Symbol;

typedef struct {
    Symbol symbols[MAX_SYMBOLS];
    int count;
    int currentScope;               // 当前作用域层级
    int scopeStart[MAX_SCOPE_DEPTH]; // 每层作用域的起始索引
    int scopeDepth;                  // 作用域嵌套深度
    char currentFunc[MAX_NAME_LEN]; // 当前解析的函数名
} SymbolTable;

void initSymbolTable(SymbolTable* st);
int pushScope(SymbolTable* st);
int popScope(SymbolTable* st);
int addSymbol(SymbolTable* st, const char* name, SymKind kind, int line);
Symbol* findSymbol(SymbolTable* st, const char* name);
Symbol* findSymbolInCurrentScope(SymbolTable* st, const char* name);
void setCurrentFunc(SymbolTable* st, const char* funcName);
void printSymbolTable(SymbolTable* st);

#endif
