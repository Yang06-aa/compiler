#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "lexer.h"
#include "parser.h"
#include "codegen.h"
#include "vm.h"

void printUsage() {
    printf("用法: compiler <源文件> [选项]\n");
    printf("选项:\n");
    printf("  -t <文件>   输出Token流到文件\n");
    printf("  -a          打印AST语法树\n");
    printf("  -c          生成汇编代码\n");
    printf("  -s          打印符号表\n");
    printf("  -o <文件>   输出汇编代码到文件\n");
    printf("  -r          运行虚拟机\n");
}

int main(int argc, char* argv[]) {
    if (argc < 2) {
        printUsage();
        return 1;
    }

    char* sourceFile = argv[1];
    char* tokenOutFile = NULL;
    char* asmOutFile = NULL;
    int printAST = 0;
    int printASM = 0;
    int printSym = 0;
    int runVMFlag = 0;
    // 解析命令行参数
    for (int i = 2; i < argc; i++) {
        if (strcmp(argv[i], "-t") == 0 && i + 1 < argc) {
            tokenOutFile = argv[++i];
        } else if (strcmp(argv[i], "-a") == 0) {
            printAST = 1;
        } else if (strcmp(argv[i], "-c") == 0) {
            printASM = 1;
        } else if (strcmp(argv[i], "-s") == 0) {
            printSym = 1;
        } else if (strcmp(argv[i], "-o") == 0 && i + 1 < argc) {
            asmOutFile = argv[++i];
        } else if (strcmp(argv[i], "-r") == 0) {
            runVMFlag = 1;
        }
    }

    // 默认行为：全部输出（如果没有指定任何选项）
    int defaultMode = (argc <= 2);

    printf("========================================\n");
    printf("   轻量级仓颉语言编译系统\n");
    printf("   编译原理实验\n");
    printf("========================================\n\n");

    // ========== 第一阶段：词法分析 ==========
    printf("【第一阶段】词法分析\n");
    printf("----------------------------------------\n");

    Lexer* lexer = initLexer(sourceFile);
    if (!lexer) {
        fprintf(stderr, "无法打开源文件: %s\n", sourceFile);
        return 1;
    }

    lexAnalyze(lexer);

    // 输出token流
    outputTokens(lexer, tokenOutFile);

    printf("\n词法分析完成。");
    if (lexer->hasError) {
        printf(" 发现词法错误，请修正后重试。\n");
    } else {
        printf(" 无词法错误。\n");
    }

    // 打印token概览
    printf("\nToken概览: 共 %d 个token\n", lexer->tokenCount);

    // ========== 第二阶段：语法分析 ==========
    printf("\n【第二阶段】语法分析\n");
    printf("----------------------------------------\n");

    Parser* parser = initParser(lexer);

    ASTNode* astRoot = parse(parser);

    if (printAST || defaultMode) {
        printf("\n===== 语法树输出 =====\n");
        if (astRoot) {
            printASTNode(astRoot, 0);
        }
    }

    if (parser->hasError) {
        printf("\n语法分析完成。发现语法错误。\n");
    } else {
        printf("\n语法分析完成。无语法错误。\n");
    }

    // 打印符号表
    if (printSym || defaultMode) {
        printSymbolTable(&parser->symTable);
    }

    // ========== 第三阶段：代码生成 ==========
    if (!parser->hasError || 1) {
        printf("\n【第三阶段】中间代码生成\n");
        printf("----------------------------------------\n");

        CodeGenerator* cg = initCodeGenerator(&parser->symTable);
        genCode(cg, astRoot);

        if (printASM || defaultMode) {
            printAssembly(cg);
        }

        // 输出汇编到文件
        if (asmOutFile) {
            FILE* fp = fopen(asmOutFile, "w");
            if (fp) {
                for (int i = 0; i < cg->count; i++) {
                    AssemblyLine* line = &cg->code[i];
                    if (line->instr[0] == 'L' && strlen(line->instr) > 1 &&
                        line->instr[1] >= '0' && line->instr[1] <= '9') {
                        fprintf(fp, "%s:\n", line->instr);
                    } else {
                        fprintf(fp, "  %-8s", line->instr);
                        if (line->op1[0]) {
                            fprintf(fp, " %s", line->op1);
                            if (line->op2[0]) {
                                fprintf(fp, ", %s", line->op2);
                            }
                        }
                        if (line->comment[0]) {
                            fprintf(fp, "\t; %s", line->comment);
                        }
                        fprintf(fp, "\n");
                    }
                }
                fclose(fp);
                printf("\n汇编代码已输出到: %s\n", asmOutFile);
            }
        }

        // ========== 第四阶段：虚拟机执行 ==========
        if (runVMFlag && !parser->hasError) {
            printf("\n【第四阶段】栈式抽象机执行\n");
            printf("----------------------------------------\n");

            VM* vm = initVM(cg->code, cg->count);
            runVM(vm);
            freeVM(vm);
        }

        // ========== 第五阶段：清理 ==========
        freeCodeGenerator(cg);
    }

    // 清理
    freeParser(parser);
    freeLexer(lexer);

    printf("\n========================================\n");
    printf("   编译结束\n");
    printf("========================================\n");

    return 0;
}
