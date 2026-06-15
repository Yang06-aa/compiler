#include "lexer.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

/* 关键字表（已排序，用于二分查找） */
const char* keywords[KEYWORD_COUNT] = {
    "as", "break", "case", "const", "continue", "default", "do", "else",
    "for", "from", "func", "if", "in", "int", "let", "main",
    "match", "read", "return", "switch", "var", "void", "where", "while", "write"
};

/* 二分查找判断是否为关键字 */
int isKeyword(const char* str) {
    int low = 0, high = KEYWORD_COUNT - 1;
    while (low <= high) {
        int mid = (low + high) / 2;
        int cmp = strcmp(str, keywords[mid]);
        if (cmp == 0) return 1;
        else if (cmp < 0) high = mid - 1;
        else low = mid + 1;
    }
    return 0;
}

const char* tokenTypeStr(TokenType t) {
    switch (t) {
        case TOKEN_KEYWORD:   return "KEYWORD";
        case TOKEN_ID:        return "ID";
        case TOKEN_NUM:       return "NUM";
        case TOKEN_OPERATOR:  return "OPERATOR";
        case TOKEN_DELIMITER: return "DELIMITER";
        case TOKEN_EOF:       return "EOF";
        case TOKEN_ERROR:     return "ERROR";
        default:              return "UNKNOWN";
    }
}

Lexer* initLexer(const char* filename) {
    FILE* fp = fopen(filename, "r");
    if (!fp) {
        fprintf(stderr, "无法打开文件: %s\n", filename);
        return NULL;
    }

    // 读取整个文件
    fseek(fp, 0, SEEK_END);
    long size = ftell(fp);
    fseek(fp, 0, SEEK_SET);

    Lexer* lexer = (Lexer*)malloc(sizeof(Lexer));
    lexer->source = (char*)malloc(size + 2);
    size_t readSize = fread(lexer->source, 1, size, fp);
    lexer->source[readSize] = '\n';  // 添加换行方便处理
    lexer->source[readSize + 1] = '\0';
    fclose(fp);

    lexer->pos = 0;
    lexer->line = 1;
    lexer->tokenCount = 0;
    lexer->tokenCapacity = 1024;
    lexer->tokens = (Token*)malloc(sizeof(Token) * lexer->tokenCapacity);
    lexer->hasError = 0;

    return lexer;
}

void freeLexer(Lexer* lexer) {
    if (lexer) {
        free(lexer->source);
        free(lexer->tokens);
        free(lexer);
    }
}

void reportLexError(Lexer* lexer, int line, const char* msg) {
    fprintf(stderr, "第%d行: %s\n", line, msg);
    lexer->hasError = 1;
}

void skipWhitespace(Lexer* lexer) {
    while (lexer->source[lexer->pos] != '\0') {
        char c = lexer->source[lexer->pos];
        if (c == ' ' || c == '\t' || c == '\r') {
            lexer->pos++;
        } else if (c == '\n') {
            lexer->pos++;
            lexer->line++;
        } else {
            break;
        }
    }
}

void skipComment(Lexer* lexer) {
    // 多行注释 /* ... */
    if (lexer->source[lexer->pos] == '/' && lexer->source[lexer->pos + 1] == '*') {
        lexer->pos += 2;
        while (lexer->source[lexer->pos] != '\0') {
            if (lexer->source[lexer->pos] == '*' && lexer->source[lexer->pos + 1] == '/') {
                lexer->pos += 2;
                return;
            }
            if (lexer->source[lexer->pos] == '\n') {
                lexer->line++;
            }
            lexer->pos++;
        }
        reportLexError(lexer, lexer->line, "未闭合的多行注释");
    }
    // 单行注释 //
    else if (lexer->source[lexer->pos] == '/' && lexer->source[lexer->pos + 1] == '/') {
        lexer->pos += 2;
        while (lexer->source[lexer->pos] != '\0' && lexer->source[lexer->pos] != '\n') {
            lexer->pos++;
        }
    }
}

Token scanIdentifier(Lexer* lexer) {
    Token token;
    int start = lexer->pos;
    token.line = lexer->line;

    while (isalnum(lexer->source[lexer->pos]) || lexer->source[lexer->pos] == '_') {
        lexer->pos++;
    }

    int len = lexer->pos - start;
    if (len >= MAX_TOKEN_LEN) len = MAX_TOKEN_LEN - 1;
    strncpy(token.lexeme, lexer->source + start, len);
    token.lexeme[len] = '\0';

    if (isKeyword(token.lexeme)) {
        token.type = TOKEN_KEYWORD;
    } else {
        token.type = TOKEN_ID;
    }
    token.intValue = 0;
    return token;
}

Token scanNumber(Lexer* lexer) {
    Token token;
    int start = lexer->pos;
    token.line = lexer->line;
    token.type = TOKEN_NUM;

    while (isdigit(lexer->source[lexer->pos])) {
        lexer->pos++;
    }

    int len = lexer->pos - start;
    if (len >= MAX_TOKEN_LEN) len = MAX_TOKEN_LEN - 1;
    strncpy(token.lexeme, lexer->source + start, len);
    token.lexeme[len] = '\0';
    token.intValue = atoi(token.lexeme);

    return token;
}

Token scanSymbol(Lexer* lexer) {
    Token token;
    token.line = lexer->line;
    token.intValue = 0;

    char c = lexer->source[lexer->pos];
    char next = lexer->source[lexer->pos + 1];

    // 处理双字符运算符
    if ((c == '>' && next == '=') ||
        (c == '<' && next == '=') ||
        (c == '!' && next == '=') ||
        (c == '=' && next == '=')) {
        token.lexeme[0] = c;
        token.lexeme[1] = next;
        token.lexeme[2] = '\0';
        token.type = TOKEN_OPERATOR;
        lexer->pos += 2;
        return token;
    }

    // 处理单字符符号
    switch (c) {
        case '+': case '-': case '*': case '/':
        case '=': case '!': case '>': case '<':
            token.lexeme[0] = c;
            token.lexeme[1] = '\0';
            token.type = TOKEN_OPERATOR;
            lexer->pos++;
            break;

        case '(': case ')': case '{': case '}':
        case '[': case ']':
        case ':': case ',': case ';':
            token.lexeme[0] = c;
            token.lexeme[1] = '\0';
            token.type = TOKEN_DELIMITER;
            lexer->pos++;
            break;

        default:
            token.lexeme[0] = c;
            token.lexeme[1] = '\0';
            token.type = TOKEN_ERROR;
            lexer->pos++;
            break;
    }

    return token;
}

void addToken(Lexer* lexer, Token token) {
    if (lexer->tokenCount >= lexer->tokenCapacity) {
        lexer->tokenCapacity *= 2;
        lexer->tokens = (Token*)realloc(lexer->tokens, sizeof(Token) * lexer->tokenCapacity);
    }
    lexer->tokens[lexer->tokenCount++] = token;
}

Token getNextToken(Lexer* lexer) {
    Token token;
    memset(&token, 0, sizeof(Token));

    skipWhitespace(lexer);

    char c = lexer->source[lexer->pos];
    if (c == '\0') {
        token.type = TOKEN_EOF;
        token.lexeme[0] = '\0';
        token.line = lexer->line;
        return token;
    }

    // 跳过注释
    if (c == '/' && (lexer->source[lexer->pos + 1] == '*' ||
                     lexer->source[lexer->pos + 1] == '/')) {
        skipComment(lexer);
        return getNextToken(lexer); // 递归获取下一个token
    }

    // 识别标识符或关键字
    if (isalpha(c) || c == '_') {
        return scanIdentifier(lexer);
    }

    // 识别数字
    if (isdigit(c)) {
        return scanNumber(lexer);
    }

    // 识别符号（运算符/界符）
    token = scanSymbol(lexer);
    return token;
}

void lexAnalyze(Lexer* lexer) {
    Token token;
    do {
        token = getNextToken(lexer);

        // 报告非法字符错误
        if (token.type == TOKEN_ERROR) {
            char msg[100];
            snprintf(msg, sizeof(msg), "非法单词 \"%s\".", token.lexeme);
            reportLexError(lexer, token.line, msg);
            continue;  // 跳过非法token
        }

        if (token.type != TOKEN_EOF) {
            addToken(lexer, token);
        }
    } while (token.type != TOKEN_EOF);
}

void outputTokens(Lexer* lexer, const char* outfile) {
    FILE* fp = stdout;
    int toFile = 0;

    if (outfile) {
        fp = fopen(outfile, "w");
        if (!fp) {
            fprintf(stderr, "无法创建token输出文件: %s\n", outfile);
            fp = stdout;
        } else {
            toFile = 1;
        }
    }

    fprintf(fp, "===== Token流输出 =====\n");
    fprintf(fp, "%-12s %-20s %s\n", "类型", "词素", "行号");
    fprintf(fp, "------------------------------\n");

    for (int i = 0; i < lexer->tokenCount; i++) {
        Token* t = &lexer->tokens[i];
        if (t->type == TOKEN_KEYWORD) {
            fprintf(fp, "%-12s %-20s %d\n", t->lexeme, t->lexeme, t->line);
        } else if (t->type == TOKEN_NUM) {
            fprintf(fp, "%-12s %-20s %d\n", "NUM", t->lexeme, t->line);
        } else {
            fprintf(fp, "%-12s %-20s %d\n", tokenTypeStr(t->type), t->lexeme, t->line);
        }
    }

    if (toFile) {
        fclose(fp);
        printf("Token流已输出到: %s\n", outfile);
    }
}
