#ifndef LEXER_H
#define LEXER_H

#define MAX_TOKEN_LEN 64
#define MAX_LINE_LEN 1024
#define KEYWORD_COUNT 25

typedef enum {
    TOKEN_KEYWORD,      // 关键字
    TOKEN_ID,           // 标识符
    TOKEN_NUM,          // 无符号整数
    TOKEN_OPERATOR,     // 运算符
    TOKEN_DELIMITER,    // 界符
    TOKEN_EOF,          // 文件结束
    TOKEN_ERROR         // 错误
} TokenType;

typedef struct {
    TokenType type;
    char lexeme[MAX_TOKEN_LEN];
    int line;           // 行号
    int intValue;       // 如果是NUM，存数值
} Token;

// 词法分析器状态
typedef struct {
    char* source;       // 源程序文本
    int pos;            // 当前位置
    int line;           // 当前行号
    int tokenCount;     // token数量
    Token* tokens;      // token数组
    int tokenCapacity;  // token数组容量
    int hasError;       // 是否有词法错误
} Lexer;

// 初始化词法分析器
Lexer* initLexer(const char* filename);

// 执行词法分析
void lexAnalyze(Lexer* lexer);

// 获取下一个token
Token getNextToken(Lexer* lexer);

// 跳过空白字符
void skipWhitespace(Lexer* lexer);

// 跳过注释
void skipComment(Lexer* lexer);

// 扫描标识符或关键字
Token scanIdentifier(Lexer* lexer);

// 扫描数字
Token scanNumber(Lexer* lexer);

// 扫描运算符或界符
Token scanSymbol(Lexer* lexer);

// 二分查找关键字
int isKeyword(const char* str);

// 输出token流到文件
void outputTokens(Lexer* lexer, const char* outfile);

// 输出错误信息到控制台
void reportLexError(Lexer* lexer, int line, const char* msg);

// 释放词法分析器
void freeLexer(Lexer* lexer);

// 获取Token类型字符串
const char* tokenTypeStr(TokenType t);

#endif
