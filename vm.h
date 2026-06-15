/**
 * ============================================================
 *  vm.h — 栈式抽象机（Stack-based Virtual Machine）头文件
 *  
 *  功能：定义虚拟机所需的所有数据结构和函数接口
 *  虚拟机是编译系统的第四阶段，负责执行 CodeGen 生成的
 *  栈式汇编指令序列
 * ============================================================
 */

#ifndef VM_H
#define VM_H

#include "codegen.h"

/* ===================== 常量定义 ===================== */

#define VM_STACK_SIZE 8192          /* 操作数栈的最大深度 */
#define VM_VAR_COUNT  1024          /* 变量表的最大容量 */
#define VM_LABEL_COUNT 256          /* 数字标签（L0, L1...）的最大数量 */
#define VM_CALL_STACK_DEPTH 256     /* 函数调用栈的最大深度 */
#define VM_NAMED_LABEL_COUNT 128    /* 命名标签（如 _func_add）的最大数量 */
#define VM_ARRAY_COUNT 64           /* 数组描述符的最大数量 */

/* ===================== 数据结构 ===================== */

/**
 * VMVar — 虚拟机运行时变量
 * 每个变量包含名称、值和初始化状态
 * 变量在首次被 STO 指令写入时自动注册到变量表
 */
typedef struct {
    char name[64];      /* 变量名（如 "l_main_i"、"g_g"） */
    int value;          /* 变量当前的值 */
    int initialized;    /* 是否已经被初始化（已赋值） */
} VMVar;

/**
 * VMArrayDesc — 数组描述符
 * 用于记录数组在 varValues 中的存储位置和大小
 * 数组元素存储在连续的 varValues 槽位中
 */
typedef struct {
    char name[64];      /* 数组名（如 "l_main_arr"） */
    int baseIndex;      /* 数组在 varValues 中的起始索引（基址） */
    int size;           /* 数组大小（元素个数） */
} VMArrayDesc;

/**
 * VMNamedLabel — 命名标签
 * 用于标识函数入口等需要按名称查找的位置
 * 对应汇编中的 DEFLABEL 指令
 */
typedef struct {
    char name[64];      /* 标签名（如 "_func_add"） */
    int address;        /* 标签对应的指令数组索引 */
} VMNamedLabel;

/**
 * VM — 虚拟机主状态结构体
 * 包含执行一条栈式程序所需的全部状态信息
 * 包括操作数栈、变量表、标签映射、调用栈、数组描述符等
 */
typedef struct {
    /* ----- 程序存储 ----- */
    AssemblyLine* prog;          /* 指向 CodeGen 生成的指令数组 */
    int progCount;               /* 指令总数量 */

    /* ----- 操作数栈 ----- */
    int* stack;                  /* 操作数栈（动态分配的数组，用于存放中间计算结果） */
    int stackPtr;                /* 栈顶指针（指向下一个空闲位置，初始为0） */

    /* ----- 变量表 ----- */
    VMVar vars[VM_VAR_COUNT];    /* 变量表，存储所有标量变量（普通变量） */
    int varValues[VM_VAR_COUNT]; /* 变量值数组，也用于存放数组元素（通过基址+偏移量访问） */
    int varValueCount;           /* varValues 中已使用的槽位数量 */
    int varCount;                /* vars 中已注册的变量数量 */

    /* ----- 数组描述符 ----- */
    VMArrayDesc arrays[VM_ARRAY_COUNT]; /* 数组描述符表 */
    int arrayCount;                     /* 已注册的数组数量 */

    /* ----- 标签映射 ----- */
    int labelMap[VM_LABEL_COUNT];       /* 数字标签映射表：标签编号 => 指令数组索引 */
                                        /* 例如 labelMap[0] = 5 表示 L0 在第5条指令处 */
    VMNamedLabel namedLabels[VM_NAMED_LABEL_COUNT]; /* 命名标签表（用于函数入口等） */
    int namedLabelCount;                /* 命名标签数量 */

    /* ----- 函数调用栈 ----- */
    int callStack[VM_CALL_STACK_DEPTH]; /* 函数调用返回地址栈 */
                                        /* CALL 指令保存返回地址，RET 指令恢复 */
    int callStackPtr;                   /* 调用栈指针 */

    /* ----- 执行状态 ----- */
    int pc;                      /* 程序计数器（Program Counter），当前指令在数组中的索引 */
    int running;                 /* 运行状态标志：1=运行中，0=已停止 */
    int stepMode;                /* 单步调试模式：1=启用（每条指令执行前后打印信息） */
    int outputCount;             /* 输出值的数量（用于记录 OUT 指令的输出历史） */
    int outputValues[128];       /* 输出值记录数组 */
} VM;

/* ===================== 函数声明 ===================== */

/* ----- 初始化与清理 ----- */
VM* initVM(AssemblyLine* prog, int progCount);  /* 创建并初始化虚拟机 */
void freeVM(VM* vm);                            /* 释放虚拟机资源 */

/* ----- 标签管理 ----- */
void buildLabelMap(VM* vm);     /* 第一遍扫描：建立所有标签到指令索引的映射 */
int findNamedLabel(VM* vm, const char* name);  /* 按名称查找命名标签的地址 */

/* ----- 执行引擎 ----- */
void runVM(VM* vm);             /* 执行主循环，逐条执行指令直到程序结束 */
int stepVM(VM* vm);             /* 单步执行一条指令 */
                                /* 返回值：0=正常，-1=出错，1=停机 */

/* ----- 变量操作 ----- */
int findVar(VM* vm, const char* name);      /* 查找变量在变量表中的索引，找不到返回-1 */
int findVarIndex(VM* vm, const char* name); /* 查找变量，找不到则自动注册新变量 */

int getVarValue(VM* vm, const char* name);  /* 获取变量值 */
void setVarValue(VM* vm, const char* name, int value);  /* 设置变量值 */

/* ----- 数组操作 ----- */
int findArray(VM* vm, const char* name);                /* 查找数组描述符 */
int getArrayElement(VM* vm, const char* name, int index);  /* 读取数组元素 arr[index] */
void setArrayElement(VM* vm, const char* name, int index, int value);  /* 写入数组元素 */

/* ----- 栈操作 ----- */
void pushStack(VM* vm, int value);  /* 将值压入操作数栈 */
int popStack(VM* vm);               /* 从操作数栈弹出值 */

/* ----- 调试输出 ----- */
void printStack(VM* vm);    /* 打印操作数栈当前内容 */
void printVMVars(VM* vm);   /* 打印所有变量和数组的当前值 */

#endif /* VM_H */
