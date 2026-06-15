#include "parser.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// ===================== AST节点操作 =====================

ASTNode* createASTNode(ASTNodeType type, const char* name, int line) {
    ASTNode* node = (ASTNode*)malloc(sizeof(ASTNode));
    node->type = type;
    strncpy(node->name, name, 31);
    node->name[31] = '\0';
    node->line = line;
    node->childCount = 0;
    node->childCapacity = 4;
    node->children = (ASTNode**)malloc(sizeof(ASTNode*) * node->childCapacity);
    memset(&node->token, 0, sizeof(Token));
    return node;
}

ASTNode* createTerminalNode(Token token) {
    ASTNode* node = (ASTNode*)malloc(sizeof(ASTNode));
    node->type = AST_TERMINAL;
    node->token = token;
    strncpy(node->name, token.lexeme, 31);
    node->name[31] = '\0';
    node->line = token.line;
    node->childCount = 0;
    node->childCapacity = 0;
    node->children = NULL;
    return node;
}

ASTNode* createEmptyNode(void) {
    ASTNode* node = (ASTNode*)malloc(sizeof(ASTNode));
    node->type = AST_EMPTY;
    node->name[0] = '\0';
    node->line = 0;
    node->childCount = 0;
    node->childCapacity = 0;
    node->children = NULL;
    memset(&node->token, 0, sizeof(Token));
    return node;
}

void addChild(ASTNode* parent, ASTNode* child) {
    if (!child) return;
    if (child->type == AST_EMPTY) {
        freeAST(child);
        return;
    }
    if (parent->childCount >= parent->childCapacity) {
        parent->childCapacity *= 2;
        parent->children = (ASTNode**)realloc(parent->children,
                               sizeof(ASTNode*) * parent->childCapacity);
    }
    parent->children[parent->childCount++] = child;
}

void freeAST(ASTNode* node) {
    if (!node) return;
    for (int i = 0; i < node->childCount; i++) {
        freeAST(node->children[i]);
    }
    free(node->children);
    free(node);
}

void printASTNode(ASTNode* node, int depth) {
    if (!node) return;
    if (node->type == AST_EMPTY) return;

    for (int i = 0; i < depth; i++) {
        printf("  ");
    }

    if (node->type == AST_TERMINAL) {
        if (strcmp(node->token.lexeme, "int") == 0 &&
            node->token.type == TOKEN_KEYWORD) {
            printf("TYPE: int\n");
        } else if (node->token.type == TOKEN_NUM) {
            printf("INT: %d\n", node->token.intValue);
        } else if (node->token.type == TOKEN_ID) {
            printf("ID: %s\n", node->token.lexeme);
        } else {
            printf("%s\n", node->token.lexeme);
        }
    } else {
        printf("%s (%d)\n", node->name, node->line);
    }

    for (int i = 0; i < node->childCount; i++) {
        printASTNode(node->children[i], depth + 1);
    }
}

// ===================== 解析器 =====================

Parser* initParser(Lexer* lexer) {
    Parser* parser = (Parser*)malloc(sizeof(Parser));
    parser->lexer = lexer;
    parser->tokenIndex = 0;
    parser->root = NULL;
    parser->hasError = 0;
    initSymbolTable(&parser->symTable);
    return parser;
}

void freeParser(Parser* parser) {
    if (parser) {
        freeAST(parser->root);
        free(parser);
    }
}

Token currentToken(Parser* parser) {
    if (parser->tokenIndex < parser->lexer->tokenCount) {
        return parser->lexer->tokens[parser->tokenIndex];
    }
    Token eof;
    memset(&eof, 0, sizeof(Token));
    eof.type = TOKEN_EOF;
    eof.line = parser->lexer->line;
    return eof;
}

Token advanceToken(Parser* parser) {
    Token tok = currentToken(parser);
    if (parser->tokenIndex < parser->lexer->tokenCount) {
        parser->tokenIndex++;
    }
    return tok;
}

int matchToken(Parser* parser, TokenType type, const char* lexeme) {
    Token tok = currentToken(parser);
    if (tok.type != type) return 0;
    if (lexeme && strcmp(tok.lexeme, lexeme) != 0) return 0;
    return 1;
}

int expectToken(Parser* parser, TokenType type, const char* lexeme) {
    if (matchToken(parser, type, lexeme)) {
        advanceToken(parser);
        return 1;
    }
    return 0;
}

void reportParseError(Parser* parser, int line, const char* msg) {
    Token tok = currentToken(parser);
    fprintf(stderr, "第%d行: %s (当前token: %s)\n", line, msg, tok.lexeme);
    parser->hasError = 1;
}

// ===================== 语法分析函数 =====================

// <program> → { <global_decl> | <fun_declaration> } <main_declaration>
ASTNode* parseProgram(Parser* parser) {
    Token tok = currentToken(parser);
    int line = tok.line;
    ASTNode* node = createASTNode(AST_PROGRAM, "Program", line);

    // 全局声明（变量）和函数声明，直到遇到 main
    while (1) {
        Token next = currentToken(parser);
        if (next.type == TOKEN_EOF) break;

        if (matchToken(parser, TOKEN_KEYWORD, "func")) {
            ASTNode* funcDecl = parseFunDeclaration(parser);
            if (funcDecl) addChild(node, funcDecl);
        }
        else if (matchToken(parser, TOKEN_KEYWORD, "var")) {
            // 全局变量声明
            ASTNode* globalDecl = parseDeclarationStat(parser);
            if (globalDecl) addChild(node, globalDecl);
        }
        else if (matchToken(parser, TOKEN_KEYWORD, "main")) {
            break;
        }
        else if (matchToken(parser, TOKEN_ID, "void") ||
                 matchToken(parser, TOKEN_KEYWORD, "void")) {
            advanceToken(parser);
        }
        else {
            break;
        }
    }

    // 主函数声明
    ASTNode* mainDecl = parseMainDeclaration(parser);
    if (mainDecl) addChild(node, mainDecl);

    return node;
}

// <fun_declaration> → func ID '(' [<param_list>] ')' [':' <type>] <fun_body>
ASTNode* parseFunDeclaration(Parser* parser) {
    Token start = currentToken(parser);
    ASTNode* node = createASTNode(AST_FUNC_DECL, "fun_declaration", start.line);

    if (!expectToken(parser, TOKEN_KEYWORD, "func")) {
        freeAST(node);
        return NULL;
    }

    char funcName[64] = "";
    if (matchToken(parser, TOKEN_ID, NULL)) {
        Token idTok = advanceToken(parser);
        strncpy(funcName, idTok.lexeme, sizeof(funcName) - 1);
        addChild(node, createTerminalNode(idTok));
        addSymbol(&parser->symTable, funcName, SYM_FUNC, idTok.line);
    } else {
        reportParseError(parser, start.line, "函数定义缺少函数名");
        freeAST(node);
        return NULL;
    }

    // 进入函数作用域
    pushScope(&parser->symTable);
    setCurrentFunc(&parser->symTable, funcName);

    // '('
    if (!expectToken(parser, TOKEN_DELIMITER, "(")) {
        reportParseError(parser, start.line, "函数定义缺少 '('");
    }

    // 参数列表
    if (!matchToken(parser, TOKEN_DELIMITER, ")")) {
        ASTNode* paramList = parseParamList(parser);
        addChild(node, paramList);
    }

    // ')'
    if (!expectToken(parser, TOKEN_DELIMITER, ")")) {
        reportParseError(parser, start.line, "函数定义缺少 ')'");
    }

    // 可选的返回类型 ':type'
    if (matchToken(parser, TOKEN_DELIMITER, ":")) {
        advanceToken(parser); // ':'
        if (matchToken(parser, TOKEN_KEYWORD, "int") ||
            matchToken(parser, TOKEN_KEYWORD, "void")) {
            Token typeTok = advanceToken(parser);
            // 检查是否为数组类型 int[N]
            if (matchToken(parser, TOKEN_DELIMITER, "[")) {
                advanceToken(parser); // '['
                expectToken(parser, TOKEN_NUM, NULL); // size
                expectToken(parser, TOKEN_DELIMITER, "]"); // ']'
            }
        }
    }

    // 函数体
    ASTNode* body = parseFunBody(parser);
    addChild(node, body);

    // 退出函数作用域
    popScope(&parser->symTable);

    return node;
}

// <main_declaration> → main '(' ')' ':' <type> <fun_body>
ASTNode* parseMainDeclaration(Parser* parser) {
    Token tok = currentToken(parser);
    ASTNode* node = createASTNode(AST_MAIN_DECL, "main_declaration", tok.line);

    if (!expectToken(parser, TOKEN_KEYWORD, "main")) {
        reportParseError(parser, tok.line, "缺少main函数");
        freeAST(node);
        return NULL;
    }

    // 进入main作用域
    pushScope(&parser->symTable);
    setCurrentFunc(&parser->symTable, "main");

    Token mainTok;
    memset(&mainTok, 0, sizeof(Token));
    mainTok.type = TOKEN_ID;
    strcpy(mainTok.lexeme, "main");
    mainTok.line = tok.line;
    addChild(node, createTerminalNode(mainTok));
    addSymbol(&parser->symTable, "main", SYM_FUNC, tok.line);

    // '('
    if (!expectToken(parser, TOKEN_DELIMITER, "(")) {
        reportParseError(parser, tok.line, "main缺少 '('");
    }

    // 可选的参数（main可以无参）
    if (!matchToken(parser, TOKEN_DELIMITER, ")")) {
        ASTNode* paramList = parseParamList(parser);
        addChild(node, paramList);
    }

    // ')'
    if (!expectToken(parser, TOKEN_DELIMITER, ")")) {
        reportParseError(parser, tok.line, "main缺少 ')'");
    }

    // 可选的返回类型
    if (matchToken(parser, TOKEN_DELIMITER, ":")) {
        advanceToken(parser);
        if (matchToken(parser, TOKEN_KEYWORD, "int") ||
            matchToken(parser, TOKEN_KEYWORD, "void")) {
            advanceToken(parser);
        }
    }

    // 函数体
    ASTNode* body = parseFunBody(parser);
    addChild(node, body);

    // 退出main作用域
    popScope(&parser->symTable);

    return node;
}

// <param_list> → <param> { ',' <param> }
// <param> → ID ':' <type>
ASTNode* parseParamList(Parser* parser) {
    Token tok = currentToken(parser);
    ASTNode* node = createASTNode(AST_PARAM_LIST, "param_list", tok.line);

    do {
        if (matchToken(parser, TOKEN_ID, NULL)) {
            Token idTok = advanceToken(parser);
            ASTNode* paramNode = createASTNode(AST_TERMINAL, "param", idTok.line);
            paramNode->token = idTok;
            addChild(node, paramNode);

            // 添加到符号表作为参数
            if (!addSymbol(&parser->symTable, idTok.lexeme, SYM_PARAM, idTok.line)) {
                char msg[100];
                snprintf(msg, sizeof(msg), "参数 \"%s\" 重复声明", idTok.lexeme);
                reportParseError(parser, idTok.line, msg);
            }

            // ':'
            if (!expectToken(parser, TOKEN_DELIMITER, ":")) {
                reportParseError(parser, idTok.line, "参数缺少 ':'");
            }

            // type
            if (matchToken(parser, TOKEN_KEYWORD, "int") ||
                matchToken(parser, TOKEN_KEYWORD, "void")) {
                advanceToken(parser);
            } else {
                reportParseError(parser, idTok.line, "参数缺少类型");
            }
        }
    } while (expectToken(parser, TOKEN_DELIMITER, ","));

    return node;
}

// <fun_body> → '{' <declaration_list> <statement_list> '}'
ASTNode* parseFunBody(Parser* parser) {
    Token tok = currentToken(parser);
    ASTNode* node = createASTNode(AST_FUNC_BODY, "function_body", tok.line);

    if (!expectToken(parser, TOKEN_DELIMITER, "{")) {
        reportParseError(parser, tok.line, "函数体缺少 '{'");
    }

    // 声明列表
    ASTNode* declList = parseDeclarationList(parser);
    addChild(node, declList);

    // 语句列表
    ASTNode* stmtList = parseStatementList(parser);
    addChild(node, stmtList);

    if (!expectToken(parser, TOKEN_DELIMITER, "}")) {
        reportParseError(parser, tok.line, "函数体缺少 '}'");
    }

    return node;
}

// <declaration_list> → { <declaration_stat> }
ASTNode* parseDeclarationList(Parser* parser) {
    Token tok = currentToken(parser);
    ASTNode* node = createASTNode(AST_DECL_LIST, "declaration_list", tok.line);

    while (matchToken(parser, TOKEN_KEYWORD, "var")) {
        ASTNode* decl = parseDeclarationStat(parser);
        addChild(node, decl);
    }

    if (node->childCount == 0) {
        freeAST(node);
        return createEmptyNode();
    }

    return node;
}
// <declaration_stat> → 'var' <decl_item> { ',' <decl_item> } ';'
// <decl_item> → ID ':' <type> [ '=' <expression> ]
// <type> → 'int' | 'int' '[' NUM ']'
ASTNode* parseDeclarationStat(Parser* parser) {
    Token tok = currentToken(parser);
    ASTNode* node = createASTNode(AST_DECL_STAT, "declaration_stat", tok.line);

    if (!expectToken(parser, TOKEN_KEYWORD, "var")) {
        reportParseError(parser, tok.line, "声明缺少'var'");
        freeAST(node);
        return createEmptyNode();
    }

    // 循环解析每个变量项: ID ':' type [ '=' expr ]
    do {
        // ID
        Token idTok;
        memset(&idTok, 0, sizeof(Token));
        if (matchToken(parser, TOKEN_ID, NULL)) {
            idTok = advanceToken(parser);
        } else {
            reportParseError(parser, tok.line, "声明缺少变量名");
            break;
        }

        // ':'
        if (!expectToken(parser, TOKEN_DELIMITER, ":")) {
            reportParseError(parser, tok.line, "声明缺少 ':'");
        }

        // 类型: int 或 int[N]
        int isArray = 0;
        int arraySize = 0;
        if (matchToken(parser, TOKEN_KEYWORD, "int")) {
            advanceToken(parser); // 'int'

            // 检查是否为数组 int[]
            if (matchToken(parser, TOKEN_DELIMITER, "[")) {
                advanceToken(parser);
                isArray = 1;
                if (matchToken(parser, TOKEN_NUM, NULL)) {
                    Token numTok = advanceToken(parser);
                    arraySize = numTok.intValue;
                } else {
                    reportParseError(parser, tok.line, "数组声明缺少大小");
                }
                if (!expectToken(parser, TOKEN_DELIMITER, "]")) {
                    reportParseError(parser, tok.line, "数组声明缺少 ']'");
                }
            }
        } else {
            reportParseError(parser, tok.line, "声明缺少类型");
        }

        // 可选的初始化: '=' <expression>
        ASTNode* initExprNode = NULL;
        if (matchToken(parser, TOKEN_OPERATOR, "=")) {
            advanceToken(parser);
            ASTNode* initExpr = parseExpression(parser);
            initExprNode = createASTNode(AST_DECL_INIT, "init", tok.line);
            addChild(initExprNode, initExpr);
        }

        // 添加到AST
        addChild(node, createTerminalNode(idTok));

        // 添加到符号表
        SymKind kind = isArray ? SYM_ARRAY : SYM_VAR;
        if (!addSymbol(&parser->symTable, idTok.lexeme, kind, idTok.line)) {
            char msg[100];
            snprintf(msg, sizeof(msg), "变量 \"%s\" 重复声明", idTok.lexeme);
            reportParseError(parser, idTok.line, msg);
        } else {
            if (isArray) {
                Symbol* sym = findSymbolInCurrentScope(&parser->symTable, idTok.lexeme);
                if (sym) {
                    sym->isArray = 1;
                    sym->arraySize = arraySize;
                }
            }
            if (initExprNode) {
                Symbol* sym = findSymbolInCurrentScope(&parser->symTable, idTok.lexeme);
                if (sym) sym->initialized = 1;
            }
        }

        // 将初始化表达式挂到声明节点
        if (initExprNode) {
            addChild(node, initExprNode);
        }
    } while (expectToken(parser, TOKEN_DELIMITER, ","));

    // ';'
    expectToken(parser, TOKEN_DELIMITER, ";");

    return node;
}
// <statement_list> → { <statement> }
ASTNode* parseStatementList(Parser* parser) {
    Token tok = currentToken(parser);
    ASTNode* node = createASTNode(AST_STMT_LIST, "statement_list", tok.line);

    while (1) {
        Token next = currentToken(parser);
        if (next.type == TOKEN_EOF || next.type == TOKEN_ERROR) break;
        if (matchToken(parser, TOKEN_DELIMITER, "}")) break;

        ASTNode* stmt = parseStatement(parser);
        if (stmt && stmt->type != AST_EMPTY) {
            addChild(node, stmt);
        } else if (stmt) {
            freeAST(stmt);
        }
    }

    if (node->childCount == 0) {
        freeAST(node);
        return createEmptyNode();
    }

    return node;
}

// <statement> → <if_stat> | <while_stat> | <do_while_stat> | <for_stat>
//             | <switch_stat> | <read_stat> | <write_stat> | <return_stat>
//             | <compound_stat> | <expression_stat>
ASTNode* parseStatement(Parser* parser) {
    Token tok = currentToken(parser);

    if (matchToken(parser, TOKEN_KEYWORD, "if"))
        return parseIfStat(parser);
    if (matchToken(parser, TOKEN_KEYWORD, "while"))
        return parseWhileStat(parser);
    if (matchToken(parser, TOKEN_KEYWORD, "do"))
        return parseDoWhileStat(parser);
    if (matchToken(parser, TOKEN_KEYWORD, "for"))
        return parseForStat(parser);
    if (matchToken(parser, TOKEN_KEYWORD, "switch"))
        return parseSwitchStat(parser);
    if (matchToken(parser, TOKEN_KEYWORD, "write"))
        return parseWriteStat(parser);
    if (matchToken(parser, TOKEN_KEYWORD, "read"))
        return parseReadStat(parser);
    if (matchToken(parser, TOKEN_KEYWORD, "return"))
        return parseReturnStat(parser);
    if (matchToken(parser, TOKEN_KEYWORD, "var"))
        return parseDeclarationStat(parser);
    if (matchToken(parser, TOKEN_DELIMITER, "{"))
        return parseCompoundStat(parser);
    return parseExpressionStat(parser);
}

// <if_stat> → if '(' <expression> ')' <statement> [else <statement>]
ASTNode* parseIfStat(Parser* parser) {
    Token tok = currentToken(parser);
    ASTNode* node = createASTNode(AST_IF_STMT, "if_stat", tok.line);

    advanceToken(parser); // 'if'

    if (!expectToken(parser, TOKEN_DELIMITER, "(")) {
        reportParseError(parser, tok.line, "if缺少 '('");
    }

    ASTNode* expr = parseExpression(parser);
    addChild(node, expr);

    if (!expectToken(parser, TOKEN_DELIMITER, ")")) {
        reportParseError(parser, tok.line, "if缺少 ')'");
    }

    ASTNode* thenStmt = parseStatement(parser);
    addChild(node, thenStmt);

    if (matchToken(parser, TOKEN_KEYWORD, "else")) {
        advanceToken(parser);
        ASTNode* elseStmt = parseStatement(parser);
        addChild(node, elseStmt);
    }

    return node;
}

// <while_stat> → while '(' <expression> ')' <statement>
ASTNode* parseWhileStat(Parser* parser) {
    Token tok = currentToken(parser);
    ASTNode* node = createASTNode(AST_WHILE_STMT, "while_stat", tok.line);

    advanceToken(parser);

    if (!expectToken(parser, TOKEN_DELIMITER, "(")) {
        reportParseError(parser, tok.line, "while缺少 '('");
    }

    ASTNode* expr = parseExpression(parser);
    addChild(node, expr);

    if (!expectToken(parser, TOKEN_DELIMITER, ")")) {
        reportParseError(parser, tok.line, "while缺少 ')'");
    }

    ASTNode* stmt = parseStatement(parser);
    addChild(node, stmt);

    return node;
}

// <do_while_stat> → do <statement> while '(' <expression> ')' ';'
ASTNode* parseDoWhileStat(Parser* parser) {
    Token tok = currentToken(parser);
    ASTNode* node = createASTNode(AST_DO_WHILE_STMT, "do_while_stat", tok.line);

    advanceToken(parser); // 'do'

    ASTNode* stmt = parseStatement(parser);
    addChild(node, stmt);

    if (!expectToken(parser, TOKEN_KEYWORD, "while")) {
        reportParseError(parser, tok.line, "do-while缺少 'while'");
    }

    if (!expectToken(parser, TOKEN_DELIMITER, "(")) {
        reportParseError(parser, tok.line, "do-while缺少 '('");
    }

    ASTNode* expr = parseExpression(parser);
    addChild(node, expr);

    if (!expectToken(parser, TOKEN_DELIMITER, ")")) {
        reportParseError(parser, tok.line, "do-while缺少 ')'");
    }

    expectToken(parser, TOKEN_DELIMITER, ";");

    return node;
}

// <switch_stat> → 'switch' '(' <expression> ')' '{' { <case_clause> } [ <default_clause> ] '}'
ASTNode* parseSwitchStat(Parser* parser) {
    Token tok = currentToken(parser);
    ASTNode* node = createASTNode(AST_SWITCH_STMT, "switch_stat", tok.line);

    advanceToken(parser); // 'switch'

    if (!expectToken(parser, TOKEN_DELIMITER, "(")) {
        reportParseError(parser, tok.line, "switch缺少 '('");
    }

    ASTNode* expr = parseExpression(parser);
    addChild(node, expr);

    if (!expectToken(parser, TOKEN_DELIMITER, ")")) {
        reportParseError(parser, tok.line, "switch缺少 ')'");
    }

    if (!expectToken(parser, TOKEN_DELIMITER, "{")) {
        reportParseError(parser, tok.line, "switch缺少 '{'");
    }

    // case子句和default子句
    while (!matchToken(parser, TOKEN_DELIMITER, "}") &&
           currentToken(parser).type != TOKEN_EOF) {

        if (matchToken(parser, TOKEN_KEYWORD, "case")) {
            advanceToken(parser); // 'case'

            ASTNode* caseNode = createASTNode(AST_TERMINAL, "case", tok.line);
            if (matchToken(parser, TOKEN_NUM, NULL)) {
                caseNode->token = advanceToken(parser);
            } else {
                reportParseError(parser, tok.line, "case缺少常量值");
            }
            addChild(node, caseNode);

            if (!expectToken(parser, TOKEN_DELIMITER, ":")) {
                reportParseError(parser, tok.line, "case缺少 ':'");
            }

            // 语句列表（直到遇到下一个case/default/}
            while (!matchToken(parser, TOKEN_KEYWORD, "case") &&
                   !matchToken(parser, TOKEN_KEYWORD, "default") &&
                   !matchToken(parser, TOKEN_DELIMITER, "}") &&
                   currentToken(parser).type != TOKEN_EOF) {
                ASTNode* caseStmt = parseStatement(parser);
                if (caseStmt) addChild(node, caseStmt);
            }
        }
        else if (matchToken(parser, TOKEN_KEYWORD, "default")) {
            advanceToken(parser); // 'default'

            ASTNode* defNode = createASTNode(AST_TERMINAL, "default", tok.line);
            Token defTok = {0};
            strcpy(defTok.lexeme, "default");
            defNode->token = defTok;
            addChild(node, defNode);

            if (!expectToken(parser, TOKEN_DELIMITER, ":")) {
                reportParseError(parser, tok.line, "default缺少 ':'");
            }

            while (!matchToken(parser, TOKEN_DELIMITER, "}") &&
                   currentToken(parser).type != TOKEN_EOF) {
                ASTNode* defStmt = parseStatement(parser);
                if (defStmt) addChild(node, defStmt);
            }
            break;
        }
        else {
            // 跳过未知token避免死循环
            advanceToken(parser);
        }
    }

    if (!expectToken(parser, TOKEN_DELIMITER, "}")) {
        reportParseError(parser, tok.line, "switch缺少 '}'");
    }

    return node;
}

// <for_stat> → for '(' ID in <expression> ')' <statement>
ASTNode* parseForStat(Parser* parser) {
    Token tok = currentToken(parser);
    ASTNode* node = createASTNode(AST_FOR_STMT, "for_stat", tok.line);

    advanceToken(parser);

    if (!expectToken(parser, TOKEN_DELIMITER, "(")) {
        reportParseError(parser, tok.line, "for缺少 '('");
    }

    if (matchToken(parser, TOKEN_ID, NULL)) {
        addChild(node, createTerminalNode(advanceToken(parser)));
    } else {
        reportParseError(parser, tok.line, "for缺少循环变量");
    }

    if (!expectToken(parser, TOKEN_KEYWORD, "in")) {
        reportParseError(parser, tok.line, "for缺少 'in'");
    }

    ASTNode* expr = parseExpression(parser);
    addChild(node, expr);

    if (!expectToken(parser, TOKEN_DELIMITER, ")")) {
        reportParseError(parser, tok.line, "for缺少 ')'");
    }

    ASTNode* stmt = parseStatement(parser);
    addChild(node, stmt);

    return node;
}

// <write_stat> → write <expression> ';'
ASTNode* parseWriteStat(Parser* parser) {
    Token tok = currentToken(parser);
    ASTNode* node = createASTNode(AST_WRITE_STMT, "write_stat", tok.line);

    advanceToken(parser); // 'write'

    ASTNode* expr = parseExpression(parser);
    addChild(node, expr);

    expectToken(parser, TOKEN_DELIMITER, ";");

    return node;
}

// <read_stat> → read ID ';'
ASTNode* parseReadStat(Parser* parser) {
    Token tok = currentToken(parser);
    ASTNode* node = createASTNode(AST_READ_STMT, "read_stat", tok.line);

    advanceToken(parser); // 'read'

    if (matchToken(parser, TOKEN_ID, NULL)) {
        Token idTok = currentToken(parser);
        if (findSymbol(&parser->symTable, idTok.lexeme) == NULL) {
            char msg[100];
            snprintf(msg, sizeof(msg), "变量 \"%s\" 未声明", idTok.lexeme);
            reportParseError(parser, idTok.line, msg);
        }
        addChild(node, createTerminalNode(advanceToken(parser)));
    } else {
        reportParseError(parser, tok.line, "read缺少变量名");
    }

    expectToken(parser, TOKEN_DELIMITER, ";");

    return node;
}

// <return_stat> → return [<expression>] ';'
ASTNode* parseReturnStat(Parser* parser) {
    Token tok = currentToken(parser);
    ASTNode* node = createASTNode(AST_RETURN_STMT, "return_stat", tok.line);

    advanceToken(parser); // 'return'

    // 如果下个token不是分号，解析表达式
    if (!matchToken(parser, TOKEN_DELIMITER, ";")) {
        ASTNode* expr = parseExpression(parser);
        addChild(node, expr);
    }

    expectToken(parser, TOKEN_DELIMITER, ";");

    return node;
}

// <compound_stat> → '{' <statement_list> '}'
ASTNode* parseCompoundStat(Parser* parser) {
    Token tok = currentToken(parser);
    ASTNode* node = createASTNode(AST_COMPOUND_STMT, "compound_stat", tok.line);

    advanceToken(parser); // '{'

    ASTNode* stmtList = parseStatementList(parser);
    addChild(node, stmtList);

    if (!expectToken(parser, TOKEN_DELIMITER, "}")) {
        reportParseError(parser, tok.line, "复合语句缺少 '}'");
    }

    return node;
}

// <expression_stat> → <expression> ';' | ';'
ASTNode* parseExpressionStat(Parser* parser) {
    Token tok = currentToken(parser);

    if (matchToken(parser, TOKEN_DELIMITER, ";")) {
        advanceToken(parser);
        return createEmptyNode();
    }

    ASTNode* expr = createASTNode(AST_EXPR_STMT, "expression_stat", tok.line);
    ASTNode* child = parseExpression(parser);
    addChild(expr, child);

    expectToken(parser, TOKEN_DELIMITER, ";");

    return expr;
}

// <expression> → ID '=' <bool_expr> | ID '[' <expression> ']' '=' <bool_expr> | <bool_expr>
ASTNode* parseExpression(Parser* parser) {
    Token tok = currentToken(parser);
    int savedIndex = parser->tokenIndex;

    // 尝试解析 ID '=' bool_expr
    if (matchToken(parser, TOKEN_ID, NULL)) {
        Token idTok = currentToken(parser);
        advanceToken(parser);

        // 尝试 ID '[' expr ']' '=' bool_expr (数组赋值)
        if (matchToken(parser, TOKEN_DELIMITER, "[")) {
            advanceToken(parser); // '['
            ASTNode* indexExpr = parseExpression(parser); // index
            if (!expectToken(parser, TOKEN_DELIMITER, "]")) {
                reportParseError(parser, tok.line, "数组下标缺少 ']'");
            }
            if (matchToken(parser, TOKEN_OPERATOR, "=")) {
                advanceToken(parser); // '='
                ASTNode* node = createASTNode(AST_ASSIGN_EXPR, "assign_expr", tok.line);
                ASTNode* arrNode = createASTNode(AST_ARRAY_ACCESS, "array_access", tok.line);
                addChild(arrNode, createTerminalNode(idTok));
                addChild(arrNode, indexExpr);
                addChild(node, arrNode);
                ASTNode* rhs = parseBoolExpr(parser);
                addChild(node, rhs);
                return node;
            }
            // 不是数组赋值而是数组读取，通过factor处理
            parser->tokenIndex = savedIndex;
            return parseBoolExpr(parser);
        }

        // 尝试 ID '=' (普通赋值)
        if (matchToken(parser, TOKEN_OPERATOR, "=")) {
            advanceToken(parser);
            if (findSymbol(&parser->symTable, idTok.lexeme) == NULL) {
                char msg[100];
                snprintf(msg, sizeof(msg), "变量 \"%s\" 未声明", idTok.lexeme);
                reportParseError(parser, idTok.line, msg);
            }
            ASTNode* node = createASTNode(AST_ASSIGN_EXPR, "assign_expr", tok.line);
            addChild(node, createTerminalNode(idTok));
            ASTNode* rhs = parseBoolExpr(parser);
            addChild(node, rhs);
            return node;
        }
        // 不是赋值，回退
        parser->tokenIndex = savedIndex;
    }

    return parseBoolExpr(parser);
}

// <bool_expr> → <additive_expr> [relop <additive_expr>]
ASTNode* parseBoolExpr(Parser* parser) {
    Token tok = currentToken(parser);
    ASTNode* node = createASTNode(AST_BOOL_EXPR, "bool_expr", tok.line);

    ASTNode* left = parseAdditiveExpr(parser);
    addChild(node, left);

    if (matchToken(parser, TOKEN_OPERATOR, ">") ||
        matchToken(parser, TOKEN_OPERATOR, "<") ||
        matchToken(parser, TOKEN_OPERATOR, ">=") ||
        matchToken(parser, TOKEN_OPERATOR, "<=") ||
        matchToken(parser, TOKEN_OPERATOR, "==") ||
        matchToken(parser, TOKEN_OPERATOR, "!=")) {
        Token opTok = advanceToken(parser);
        addChild(node, createTerminalNode(opTok));
        ASTNode* right = parseAdditiveExpr(parser);
        addChild(node, right);
    }

    return node;
}

// <additive_expr> → <term> {('+'|'-') <term>}
ASTNode* parseAdditiveExpr(Parser* parser) {
    Token tok = currentToken(parser);
    ASTNode* node = createASTNode(AST_ADDITIVE_EXPR, "additive_expr", tok.line);

    ASTNode* first = parseTerm(parser);
    addChild(node, first);

    while (matchToken(parser, TOKEN_OPERATOR, "+") ||
           matchToken(parser, TOKEN_OPERATOR, "-")) {
        Token opTok = advanceToken(parser);
        addChild(node, createTerminalNode(opTok));
        ASTNode* next = parseTerm(parser);
        addChild(node, next);
    }

    return node;
}

// <term> → <factor> {('*'|'/') <factor>}
ASTNode* parseTerm(Parser* parser) {
    Token tok = currentToken(parser);
    ASTNode* node = createASTNode(AST_TERM_EXPR, "term", tok.line);

    ASTNode* first = parseFactor(parser);
    addChild(node, first);

    while (matchToken(parser, TOKEN_OPERATOR, "*") ||
           matchToken(parser, TOKEN_OPERATOR, "/")) {
        Token opTok = advanceToken(parser);
        addChild(node, createTerminalNode(opTok));
        ASTNode* next = parseFactor(parser);
        addChild(node, next);
    }

    return node;
}

// <factor> → '(' <expression> ')'
//          | ID '(' [<arg_list>] ')'    // 函数调用
//          | ID '[' <expression> ']'     // 数组访问
//          | ID
//          | NUM
ASTNode* parseFactor(Parser* parser) {
    Token tok = currentToken(parser);
    ASTNode* node = createASTNode(AST_FACTOR_EXPR, "factor", tok.line);

    if (matchToken(parser, TOKEN_DELIMITER, "(")) {
        advanceToken(parser); // '('
        ASTNode* expr = parseExpression(parser);
        addChild(node, expr);
        if (!expectToken(parser, TOKEN_DELIMITER, ")")) {
            reportParseError(parser, tok.line, "表达式缺少 ')'");
        }
    }
    else if (matchToken(parser, TOKEN_ID, NULL)) {
        Token idTok = currentToken(parser);
        // 先检查变量是否声明
        Symbol* sym = findSymbol(&parser->symTable, idTok.lexeme);
        if (sym == NULL) {
            char msg[100];
            snprintf(msg, sizeof(msg), "变量 \"%s\" 未声明", idTok.lexeme);
            reportParseError(parser, idTok.line, msg);
        }

        advanceToken(parser); // consume ID

        // 判断是函数调用还是数组访问
        if (matchToken(parser, TOKEN_DELIMITER, "(")) {
            // 函数调用
            ASTNode* callNode = createASTNode(AST_FUNC_CALL, "func_call", tok.line);
            addChild(callNode, createTerminalNode(idTok));
            advanceToken(parser); // '('

            // 参数列表
            if (!matchToken(parser, TOKEN_DELIMITER, ")")) {
                ASTNode* argList = parseArgList(parser);
                addChild(callNode, argList);
            }

            if (!expectToken(parser, TOKEN_DELIMITER, ")")) {
                reportParseError(parser, tok.line, "函数调用缺少 ')'");
            }

            addChild(node, callNode);
        }
        else if (matchToken(parser, TOKEN_DELIMITER, "[")) {
            // 数组访问 arr[expr]
            if (sym && !sym->isArray) {
                reportParseError(parser, idTok.line, "非数组变量不能使用下标访问");
            }

            ASTNode* arrNode = createASTNode(AST_ARRAY_ACCESS, "array_access", tok.line);
            addChild(arrNode, createTerminalNode(idTok));

            advanceToken(parser); // '['
            ASTNode* indexExpr = parseExpression(parser);
            addChild(arrNode, indexExpr);

            if (!expectToken(parser, TOKEN_DELIMITER, "]")) {
                reportParseError(parser, tok.line, "数组访问缺少 ']'");
            }

            addChild(node, arrNode);
        }
        else {
            // 普通变量访问
            addChild(node, createTerminalNode(idTok));
        }
    }
    else if (matchToken(parser, TOKEN_NUM, NULL)) {
        addChild(node, createTerminalNode(advanceToken(parser)));
    }
    else {
        reportParseError(parser, tok.line, "非法的因子");
        freeAST(node);
        return createEmptyNode();
    }

    return node;
}

// <arg_list> → <expression> { ',' <expression> }
ASTNode* parseArgList(Parser* parser) {
    Token tok = currentToken(parser);
    ASTNode* node = createASTNode(AST_FACTOR_EXPR, "arg_list", tok.line);

    ASTNode* firstArg = parseExpression(parser);
    addChild(node, firstArg);

    while (matchToken(parser, TOKEN_DELIMITER, ",")) {
        advanceToken(parser); // ','
        ASTNode* nextArg = parseExpression(parser);
        addChild(node, nextArg);
    }

    return node;
}

// 解析入口
ASTNode* parse(Parser* parser) {
    parser->root = parseProgram(parser);
    return parser->root;
}
