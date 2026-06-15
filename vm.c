/**
 * ============================================================
 *  vm.c — 栈式抽象机（Stack-based Virtual Machine）实现
 *  
 *  本文件是编译系统的第四阶段（执行阶段），负责逐条执行
 *  CodeGen 生成的栈式汇编指令，最终输出程序运行结果。
 *  
 *  核心概念：
 *  - 操作数栈（Operand Stack）：所有运算在栈顶隐式进行
 *  - 程序计数器（PC）：记录当前执行到哪条指令
 *  - 标签映射（Label Map）：用于控制流跳转（if/while/switch等）
 *  - 调用栈（Call Stack）：用于函数调用的返回地址管理
 *  - 变量表 + 数组描述符：运行时数据存储
 *  
 *  执行流水线：取指 → 译码 → 执行 → 更新PC
 * ============================================================
 */

#include "vm.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

/* ==========================================================
 *  初始化与清理
 * ========================================================== */

/**
 * initVM — 创建并初始化虚拟机实例
 * 
 * 【功能】
 *   为虚拟机分配内存，初始化所有状态变量为初始值
 * 
 * 【参数】
 *   prog       : CodeGen 生成的指令数组
 *   progCount  : 指令数量
 * 
 * 【返回值】
 *   指向初始化后的 VM 结构体的指针
 * 
 * 【说明】
 *   - 指令数组直接引用 CodeGen 的输出，不复制数据
 *   - 操作数栈动态分配，容量为 VM_STACK_SIZE
 *   - 所有标签映射初始化为 -1（未定义）
 *   - 所有变量表和数组表清零
 */
VM* initVM(AssemblyLine* prog, int progCount) {
    /* 分配 VM 结构体内存 */
    VM* vm = (VM*)malloc(sizeof(VM));
    
    /* ---- 关联指令程序 ---- */
    vm->prog = prog;                /* 指向指令数组（引用 CodeGen 的输出） */
    vm->progCount = progCount;      /* 记录指令总数 */
    
    /* ---- 初始化操作数栈 ---- */
    vm->stack = (int*)malloc(sizeof(int) * VM_STACK_SIZE);  /* 分配栈空间 */
    vm->stackPtr = 0;               /* 栈顶指针初始化为 0（空栈） */
    
    /* ---- 初始化变量表 ---- */
    vm->varCount = 0;               /* 变量数量为 0 */
    vm->varValueCount = 0;          /* 变量值槽位数为 0 */
    
    /* ---- 初始化数组描述符 ---- */
    vm->arrayCount = 0;             /* 数组数量为 0 */
    
    /* ---- 初始化执行状态 ---- */
    vm->pc = 0;                     /* 程序计数器从第 0 条指令开始 */
    vm->running = 1;                /* 设置为运行状态 */
    vm->stepMode = 0;               /* 默认关闭单步调试模式 */
    vm->outputCount = 0;            /* 输出记录数为 0 */
    vm->callStackPtr = 0;           /* 调用栈指针初始化为 0 */
    vm->namedLabelCount = 0;        /* 命名标签数量为 0 */
    
    /* ---- 初始化标签映射表 ---- */
    /* 将所有数字标签的地址初始化为 -1（表示未定义） */
    for (int i = 0; i < VM_LABEL_COUNT; i++) {
        vm->labelMap[i] = -1;
    }
    /* 将所有命名标签的地址和名称清零 */
    for (int i = 0; i < VM_NAMED_LABEL_COUNT; i++) {
        vm->namedLabels[i].address = -1;
        vm->namedLabels[i].name[0] = '\0';
    }
    
    /* ---- 清空变量表和数组表 ---- */
    memset(vm->vars, 0, sizeof(vm->vars));      /* 全部置零 */
    memset(vm->varValues, 0, sizeof(vm->varValues));  /* 全部置零 */
    memset(vm->arrays, 0, sizeof(vm->arrays));  /* 全部置零 */
    
    return vm;
}

/**
 * freeVM — 释放虚拟机占用的资源
 * 
 * 【注意】
 *   只释放 VM 结构体自身和操作数栈的内存
 *   指令数组由 CodeGen 管理，不在本函数中释放
 */
void freeVM(VM* vm) {
    if (vm) {
        free(vm->stack);    /* 释放操作数栈 */
        free(vm);           /* 释放 VM 结构体 */
    }
}

/* ==========================================================
 *  标签管理（Label Management）
 * ========================================================== */

/**
 * isLabel — 判断指令助记符是否为数字标签格式
 * 
 * 数字标签格式：以 'L' 开头，后跟数字，如 "L0"、"L1"、"L12"
 * 这些标签由 CodeGen 生成，用于 BR/BRF 指令的跳转目标
 * 
 * 【返回值】
 *   1 = 是标签，0 = 不是标签
 */
int isLabel(const char* instr) {
    if (!instr || instr[0] != 'L') return 0;    /* 必须以 L 开头 */
    if (strlen(instr) < 2) return 0;            /* 至少 L + 一个数字 */
    for (int i = 1; instr[i]; i++) {            /* 检查后面是否全是数字 */
        if (!isdigit(instr[i])) return 0;
    }
    return 1;
}

/**
 * getLabelNum — 从标签指令中提取数字编号
 * 
 * 【示例】
 *   "L0" → 返回 0
 *   "L12" → 返回 12
 *   "ENTER" → 返回 -1（不是标签）
 */
int getLabelNum(const char* instr) {
    if (!isLabel(instr)) return -1;     /* 不是标签则返回 -1 */
    return atoi(instr + 1);             /* 跳过 'L'，将剩余数字转换为整数 */
}

/**
 * buildLabelMap — 构建标签映射表
 * 
 * 【功能】
 *   在执行程序之前，先对全部指令进行第一遍扫描
 *   建立所有标签（L0, L1 等）和命名标签（_func_add 等）到指令索引的映射
 *   这样后续跳转指令就能 O(1) 时间找到目标位置
 * 
 * 【处理两种标签】
 *   1. 数字标签：如 "L0"、"L1"，用于 if/while/switch 的控制流跳转
 *   2. 命名标签：通过 DEFLABEL name 定义，用于函数入口等
 * 
 * 【执行时机】
 *   在 runVM() 中首次执行指令前调用
 */
void buildLabelMap(VM* vm) {
    for (int i = 0; i < vm->progCount; i++) {
        const char* instr = vm->prog[i].instr;
        
        /* ---- 处理数字标签 ---- */
        int labelNum = getLabelNum(instr);
        if (labelNum >= 0 && labelNum < VM_LABEL_COUNT) {
            vm->labelMap[labelNum] = i;     /* 记录 Ln 在第 i 条指令 */
        }
        
        /* ---- 处理命名标签（如 _func_add） ---- */
        if (strcmp(instr, "DEFLABEL") == 0) {
            if (vm->namedLabelCount < VM_NAMED_LABEL_COUNT) {
                /* 记录标签名和对应的指令地址 */
                strncpy(vm->namedLabels[vm->namedLabelCount].name,
                        vm->prog[i].op1, 63);
                vm->namedLabels[vm->namedLabelCount].address = i;
                vm->namedLabelCount++;
            }
        }
    }
}

/**
 * findNamedLabel — 按名称查找命名标签的指令地址
 * 
 * 【参数】
 *   name : 标签名称（如 "_func_add"）
 * 
 * 【返回值】
 *   标签对应的指令数组索引，未找到则返回 -1
 * 
 * 【用途】
 *   主要用于 CALL 指令查找函数入口地址
 */
int findNamedLabel(VM* vm, const char* name) {
    for (int i = 0; i < vm->namedLabelCount; i++) {
        if (strcmp(vm->namedLabels[i].name, name) == 0) {
            return vm->namedLabels[i].address;  /* 找到，返回地址 */
        }
    }
    return -1;  /* 未找到 */
}

/* ==========================================================
 *  变量管理（Variable Management）
 * ========================================================== */

/**
 * findVar — 在变量表中查找变量
 * 
 * 【参数】
 *   name : 变量名（如 "l_main_i"、"g_g"、"p_add_x"）
 * 
 * 【返回值】
 *   变量在 vars 数组中的索引，未找到则返回 -1
 * 
 * 【说明】
 *   只查找不添加，适用于只需要读取变量值的场景
 */
int findVar(VM* vm, const char* name) {
    for (int i = 0; i < vm->varCount; i++) {
        if (strcmp(vm->vars[i].name, name) == 0) {
            return i;   /* 找到了，返回索引 */
        }
    }
    return -1;  /* 没找到 */
}

/**
 * findVarIndex — 查找变量，找不到则自动注册为新变量
 * 
 * 【功能】
 *   如果变量已存在，返回其索引
 *   如果变量不存在，自动在变量表中注册一个新变量（值为0，未初始化）
 * 
 * 【说明】
 *   这种"自动注册"机制简化了变量管理
 *   STO 指令执行时会调用此函数，写入前自动创建变量
 */
int findVarIndex(VM* vm, const char* name) {
    /* 第一步：先在现有变量表中查找 */
    for (int i = 0; i < vm->varCount; i++) {
        if (strcmp(vm->vars[i].name, name) == 0) {
            return i;   /* 找到了，返回索引 */
        }
    }
    
    /* 第二步：没找到，作为新变量注册 */
    if (vm->varCount < VM_VAR_COUNT) {
        int idx = vm->varCount++;               /* 新变量在表中的位置 */
        strncpy(vm->vars[idx].name, name, 63);  /* 复制变量名 */
        vm->vars[idx].name[63] = '\0';          /* 确保字符串终止 */
        vm->vars[idx].value = 0;                /* 初始值为 0 */
        vm->vars[idx].initialized = 0;          /* 标记为未初始化 */
        
        /* 确保 varValues 数组有足够的槽位 */
        if (vm->varValueCount <= idx) {
            vm->varValueCount = idx + 1;
        }
        
        return idx;  /* 返回新变量的索引 */
    }
    
    /* 变量表已满，报错 */
    fprintf(stderr, "VM运行时错误: 变量表已满\n");
    return -1;
}

/**
 * getVarValue — 获取变量的值
 * 
 * 【参数】
 *   name : 变量名
 * 
 * 【返回值】
 *   变量的当前值，变量不存在则报错并返回 0
 */
int getVarValue(VM* vm, const char* name) {
    int idx = findVar(vm, name);    /* 查找变量 */
    if (idx >= 0) {
        return vm->vars[idx].value; /* 找到，返回值 */
    }
    /* 未定义的变量：报错 */
    fprintf(stderr, "VM运行时错误: 未定义的变量 %s\n", name);
    return 0;
}

/**
 * setVarValue — 设置变量的值
 * 
 * 【说明】
 *   如果变量不存在，会自动注册（通过 findVarIndex）
 *   设置值的同时将 initialized 标记为 1
 */
void setVarValue(VM* vm, const char* name, int value) {
    int idx = findVarIndex(vm, name);   /* 查找或注册变量 */
    if (idx >= 0) {
        vm->vars[idx].value = value;        /* 设置值 */
        vm->vars[idx].initialized = 1;      /* 标记为已初始化 */
    }
}

/* ==========================================================
 *  数组管理（Array Management）
 * ========================================================== */

/**
 * findArray — 查找数组描述符
 * 
 * 【参数】
 *   name : 数组名
 * 
 * 【返回值】
 *   数组描述符在 arrays 数组中的索引，未找到则返回 -1
 */
int findArray(VM* vm, const char* name) {
    for (int i = 0; i < vm->arrayCount; i++) {
        if (strcmp(vm->arrays[i].name, name) == 0) {
            return i;   /* 找到了 */
        }
    }
    return -1;  /* 未找到 */
}

/**
 * getArrayElement — 读取数组元素 arr[index]
 * 
 * 【执行流程】
 *   1. 查找数组描述符，获取基址（baseIndex）和大小（size）
 *   2. 检查下标是否越界（0 <= index < size）
 *   3. 通过 baseIndex + index 计算实际存储位置
 *   4. 从 varValues 中读取该位置的值并返回
 * 
 * 【安全机制】
 *   包含运行时的下标越界检查
 */
int getArrayElement(VM* vm, const char* name, int index) {
    /* 查找数组 */
    int arrIdx = findArray(vm, name);
    if (arrIdx < 0) {
        fprintf(stderr, "VM运行时错误: 未定义的数组 %s\n", name);
        return 0;
    }
    
    VMArrayDesc* arr = &vm->arrays[arrIdx];
    
    /* 越界检查 */
    if (index < 0 || index >= arr->size) {
        fprintf(stderr, "VM运行时错误: 数组 %s 下标越界 (index=%d, size=%d)\n",
                name, index, arr->size);
        return 0;
    }
    
    /* 计算实际位置并返回值 */
    int pos = arr->baseIndex + index;
    if (pos < vm->varValueCount) {
        return vm->varValues[pos];  /* 返回数组元素的值 */
    }
    return 0;  /* 槽位尚未使用，返回 0 */
}

/**
 * setArrayElement — 写入数组元素 arr[index] = value
 * 
 * 【执行流程】
 *   1. 查找数组描述符
 *   2. 检查下标越界
 *   3. 计算存储位置（baseIndex + index）
 *   4. 扩展 varValues 数组（如果必要）
 *   5. 写入值
 */
void setArrayElement(VM* vm, const char* name, int index, int value) {
    /* 查找数组 */
    int arrIdx = findArray(vm, name);
    if (arrIdx < 0) {
        fprintf(stderr, "VM运行时错误: 未定义的数组 %s\n", name);
        return;
    }
    
    VMArrayDesc* arr = &vm->arrays[arrIdx];
    
    /* 越界检查 */
    if (index < 0 || index >= arr->size) {
        fprintf(stderr, "VM运行时错误: 数组 %s 下标越界 (index=%d, size=%d)\n",
                name, index, arr->size);
        return;
    }
    
    /* 计算实际存储位置 */
    int pos = arr->baseIndex + index;
    
    /* 如果位置超出当前 varValues 范围，扩展数组 */
    while (pos >= vm->varValueCount) {
        vm->varValues[vm->varValueCount++] = 0;  /* 填充 0 */
    }
    
    /* 写入值 */
    vm->varValues[pos] = value;
}

/* ==========================================================
 *  操作数栈管理（Operand Stack Management）
 * ========================================================== */

/**
 * pushStack — 将值压入操作数栈
 * 
 * 【说明】
 *   栈满时会报错并停止虚拟机运行
 *   栈指针指向下一个空闲位置（栈顶+1）
 */
void pushStack(VM* vm, int value) {
    if (vm->stackPtr >= VM_STACK_SIZE) {
        fprintf(stderr, "VM运行时错误: 栈溢出\n");
        vm->running = 0;    /* 栈溢出，停止运行 */
        return;
    }
    vm->stack[vm->stackPtr++] = value;  /* 压栈：先放值，栈指针后移 */
}

/**
 * popStack — 从操作数栈弹出值
 * 
 * 【说明】
 *   栈空时报错并停止虚拟机运行
 *   栈指针指向下一个空闲位置，所以先减指针再取值
 * 
 * 【返回值】
 *   栈顶的值
 */
int popStack(VM* vm) {
    if (vm->stackPtr <= 0) {
        fprintf(stderr, "VM运行时错误: 栈为空\n");
        vm->running = 0;    /* 空栈操作，停止运行 */
        return 0;
    }
    return vm->stack[--vm->stackPtr];  /* 出栈：栈指针先减，再取值 */
}

/* ==========================================================
 *  调试输出（Debug Output）
 * ========================================================== */

/**
 * printStack — 打印操作数栈的当前内容
 * 
 * 【格式】
 *   [栈] 30 10 20 ...
 *   栈顶在最左边，栈底在最右边
 */
void printStack(VM* vm) {
    printf("  [栈] ");
    if (vm->stackPtr == 0) {
        printf("(空)");     /* 空栈 */
    } else {
        /* 从栈底到栈顶依次打印 */
        for (int i = 0; i < vm->stackPtr; i++) {
            printf("%d ", vm->stack[i]);
        }
    }
    printf("\n");
}

/**
 * printVMVars — 打印所有变量和数组的当前值
 * 
 * 【输出内容】
 *   1. 所有标量变量的名称和值
 *   2. 所有数组的名称、大小和元素值
 * 
 * 【调用时机】
 *   程序执行结束后由 runVM() 调用
 */
void printVMVars(VM* vm) {
    printf("\n===== VM运行时变量表 =====\n");
    printf("%-30s %s\n", "变量名", "值");
    printf("----------------------------------\n");
    
    /* ---- 打印标量变量 ---- */
    for (int i = 0; i < vm->varCount; i++) {
        if (vm->vars[i].name[0] != '\0') {
            printf("%-30s %d\n", vm->vars[i].name, vm->vars[i].value);
        }
    }
    
    /* ---- 打印数组内容 ---- */
    for (int i = 0; i < vm->arrayCount; i++) {
        printf("数组 %s[%d]: ", vm->arrays[i].name, vm->arrays[i].size);
        for (int j = 0; j < vm->arrays[i].size; j++) {
            int pos = vm->arrays[i].baseIndex + j;
            printf("%d ", pos < vm->varValueCount ? vm->varValues[pos] : 0);
        }
        printf("\n");
    }
}

/* ==========================================================
 *  指令执行引擎（Instruction Execution Engine）
 * ========================================================== */

/**
 * stepVM — 单步执行一条指令
 * 
 * 【功能】
 *   这是虚拟机的核心函数，实现"取指→译码→执行"的完整流水线
 *   根据当前 PC 指向的指令，执行对应的操作
 * 
 * 【执行流程】
 *   1. 检查 PC 是否在有效范围内
 *   2. 跳过标签行（L0, L1... 和 DEFLABEL）
 *   3. 如果 stepMode 开启，打印当前指令信息
 *   4. 根据指令助记符选择执行逻辑
 *   5. 更新 PC 指向下一条指令
 * 
 * 【指令处理原则】
 *   - 算术/比较指令：从栈弹出操作数 → 计算 → 结果压回栈
 *   - 数据传送指令：LOAD 系列压栈，STO 出栈存变量
 *   - 跳转指令：修改 PC 值
 *   - 函数调用：操作调用栈
 *   - 数组操作：通过数组描述符访问 varValues
 * 
 * 【返回值】
 *   0 = 正常执行完毕（继续下一条）
 *   -1 = 发生运行时错误
 *   1 = 程序终止（遇到 STOP 或主函数 RET）
 */
int stepVM(VM* vm) {
    /* ---- PC 范围检查 ---- */
    if (vm->pc < 0 || vm->pc >= vm->progCount) {
        vm->running = 0;    /* PC 越界，停止运行 */
        return 1;
    }

    /* ---- 取指令：从指令数组中获取当前 PC 指向的指令 ---- */
    AssemblyLine* line = &vm->prog[vm->pc];
    const char* instr = line->instr;    /* 指令助记符，如 "ADD"、"LOAD" */
    const char* op1 = line->op1;        /* 操作数1 */
    const char* op2 = line->op2;        /* 操作数2 */
    int currentPC = vm->pc;             /* 记录当前 PC，用于调试输出 */

    /* ---- 处理标签指令（不执行实际操作） ---- */
    /* 数字标签（L0, L1...）：只是标记位置，直接跳过 */
    if (isLabel(instr)) {
        vm->pc++;
        return 0;
    }
    /* 命名标签（DEFLABEL）：只是标记位置，直接跳过 */
    if (strcmp(instr, "DEFLABEL") == 0) {
        vm->pc++;
        return 0;
    }

    /* ---- 单步调试模式：打印当前指令信息 ---- */
    if (vm->stepMode) {
        printf("[%3d] %-8s", currentPC, instr);    /* 打印 PC 和指令名 */
        if (op1[0]) printf(" %s", op1);             /* 打印操作数1 */
        if (op2[0]) printf(", %s", op2);            /* 打印操作数2 */
        if (line->comment[0]) printf("\t; %s", line->comment);  /* 打印注释 */
        printf("\n");
    }

    /* =============================================================
     *  指令译码与执行（Instruction Decode & Execute）
     *  
     *  每条指令的执行模式：
     *    1. 从操作数栈弹出需要的数据
     *    2. 执行运算
     *    3. 将结果（如果有）压回操作数栈
     *    4. 更新 PC 到下一条指令
     * ============================================================= */

    /* ---------- STOP：程序终止 ---------- */
    if (strcmp(instr, "STOP") == 0) {
        vm->running = 0;        /* 设置运行标志为停止 */
        vm->pc++;
        if (vm->stepMode) printf("  → 程序终止\n");
        return 1;               /* 返回 1 表示停机 */
    }
    
    /* ---------- ENTER：程序/块入口标记 ---------- */
    /* 不执行实际操作，仅作为结构标记，直接跳过 */
    else if (strcmp(instr, "ENTER") == 0) {
        vm->pc++;
    }
    
    /* ========== 数据传送指令 ========== */
    
    /* LOADI const：将整型常量压入操作数栈 */
    /* 示例：LOADI 10 → 栈：[10] */
    else if (strcmp(instr, "LOADI") == 0) {
        int val = atoi(op1);            /* 将字符串操作数转为整数 */
        pushStack(vm, val);             /* 压入栈顶 */
        vm->pc++;
        if (vm->stepMode) printf("  → 压入常量: %d\n", val);
    }
    
    /* LOAD var_name：将变量的值加载到栈顶 */
    /* 示例：LOAD x → 如果 x=10，则 栈：[10] */
    else if (strcmp(instr, "LOAD") == 0) {
        int val = getVarValue(vm, op1); /* 从变量表获取值 */
        pushStack(vm, val);             /* 压入栈顶 */
        vm->pc++;
        if (vm->stepMode) printf("  → 加载变量 %s = %d\n", op1, val);
    }
    
    /* STO var_name：将栈顶值弹出并存入变量 */
    /* 示例：栈：[30] → STO x → x = 30，栈：[] */
    else if (strcmp(instr, "STO") == 0) {
        int val = popStack(vm);         /* 弹出栈顶值 */
        setVarValue(vm, op1, val);      /* 存入指定变量 */
        vm->pc++;
        if (vm->stepMode) printf("  → 存储 %d 到 %s\n", val, op1);
    }
    
    /* ========== 算术运算指令 ========== */
    /* 所有算术运算都遵循栈式语义：
     *   先弹出右操作数（b），再弹出左操作数（a）
     *   计算结果后压回栈顶 */
    
    /* ADD：加法 (a + b) */
    /* 栈：[a, b] → 弹出 b, 弹出 a → 计算 a+b → 栈：[a+b] */
    else if (strcmp(instr, "ADD") == 0) {
        int b = popStack(vm);   /* 弹出右操作数 */
        int a = popStack(vm);   /* 弹出左操作数 */
        pushStack(vm, a + b);   /* 计算结果压栈 */
        vm->pc++;
        if (vm->stepMode) printf("  → %d + %d = %d\n", a, b, a + b);
    }
    
    /* SUB：减法 (a - b) */
    else if (strcmp(instr, "SUB") == 0) {
        int b = popStack(vm);
        int a = popStack(vm);
        pushStack(vm, a - b);
        vm->pc++;
        if (vm->stepMode) printf("  → %d - %d = %d\n", a, b, a - b);
    }
    
    /* MULT：乘法 (a * b) */
    else if (strcmp(instr, "MULT") == 0) {
        int b = popStack(vm);
        int a = popStack(vm);
        pushStack(vm, a * b);
        vm->pc++;
        if (vm->stepMode) printf("  → %d * %d = %d\n", a, b, a * b);
    }
    
    /* DIV：除法 (a / b)，含除零检查 */
    else if (strcmp(instr, "DIV") == 0) {
        int b = popStack(vm);
        int a = popStack(vm);
        /* 除零错误检查 */
        if (b == 0) {
            fprintf(stderr, "VM运行时错误: 除零错误\n");
            vm->running = 0;
            return -1;  /* 返回 -1 表示出错 */
        }
        pushStack(vm, a / b);
        vm->pc++;
        if (vm->stepMode) printf("  → %d / %d = %d\n", a, b, a / b);
    }
    
    /* ========== 关系比较指令 ========== */
    /* 比较栈顶两个元素，结果用 1（真）或 0（假）表示 */
    /* 同样先弹出 b（右操作数），再弹出 a（左操作数） */
    
    /* GT：大于 (a > b) */
    else if (strcmp(instr, "GT") == 0) {
        int b = popStack(vm);
        int a = popStack(vm);
        pushStack(vm, a > b ? 1 : 0);   /* 真压1，假压0 */
        vm->pc++;
        if (vm->stepMode) printf("  → %d > %d = %d\n", a, b, a > b);
    }
    
    /* LES：小于 (a < b) */
    else if (strcmp(instr, "LES") == 0) {
        int b = popStack(vm);
        int a = popStack(vm);
        pushStack(vm, a < b ? 1 : 0);
        vm->pc++;
        if (vm->stepMode) printf("  → %d < %d = %d\n", a, b, a < b);
    }
    
    /* GE：大于等于 (a >= b) */
    else if (strcmp(instr, "GE") == 0) {
        int b = popStack(vm);
        int a = popStack(vm);
        pushStack(vm, a >= b ? 1 : 0);
        vm->pc++;
        if (vm->stepMode) printf("  → %d >= %d = %d\n", a, b, a >= b);
    }
    
    /* LE：小于等于 (a <= b) */
    else if (strcmp(instr, "LE") == 0) {
        int b = popStack(vm);
        int a = popStack(vm);
        pushStack(vm, a <= b ? 1 : 0);
        vm->pc++;
        if (vm->stepMode) printf("  → %d <= %d = %d\n", a, b, a <= b);
    }
    
    /* EQ：相等 (a == b) */
    else if (strcmp(instr, "EQ") == 0) {
        int b = popStack(vm);
        int a = popStack(vm);
        pushStack(vm, a == b ? 1 : 0);
        vm->pc++;
        if (vm->stepMode) printf("  → %d == %d = %d\n", a, b, a == b);
    }
    
    /* NOTEQ：不相等 (a != b) */
    else if (strcmp(instr, "NOTEQ") == 0) {
        int b = popStack(vm);
        int a = popStack(vm);
        pushStack(vm, a != b ? 1 : 0);
        vm->pc++;
        if (vm->stepMode) printf("  → %d != %d = %d\n", a, b, a != b);
    }
    
    /* ========== 输入输出指令 ========== */
    
    /* OUT：输出栈顶值 */
    /* 弹出栈顶值，打印到控制台，并记录到输出历史 */
    else if (strcmp(instr, "OUT") == 0) {
        int val = popStack(vm);             /* 弹出要输出的值 */
        printf("VM输出: %d\n", val);         /* 打印到控制台 */
        /* 记录到输出历史（最多128条） */
        if (vm->outputCount < 128) {
            vm->outputValues[vm->outputCount++] = val;
        }
        vm->pc++;
        if (vm->stepMode) printf("  → 输出: %d\n", val);
    }
    
    /* IN：从控制台读取输入 */
    /* 读取用户输入的整数并压入栈顶 */
    else if (strcmp(instr, "IN") == 0) {
        int val;
        printf("VM输入: ");                 /* 提示用户输入 */
        if (scanf("%d", &val) != 1) {       /* 读取整数 */
            fprintf(stderr, "VM运行时错误: 输入读取失败\n");
            val = 0;
        }
        pushStack(vm, val);                 /* 输入值压栈 */
        vm->pc++;
        if (vm->stepMode) printf("  → 输入: %d\n", val);
    }
    
    /* ========== 控制流跳转指令 ========== */
    
    /* BR label：无条件跳转 */
    /* 直接跳转到指定标签处执行，不依赖任何条件 */
    else if (strcmp(instr, "BR") == 0) {
        int labelNum = getLabelNum(op1);    /* 从操作数中提取标签编号 */
        if (labelNum >= 0 && vm->labelMap[labelNum] >= 0) {
            /* PC 设为标签地址+1（跳过标签行本身） */
            vm->pc = vm->labelMap[labelNum] + 1;
            if (vm->stepMode) printf("  → 跳转到 %s (指令 %d)\n", op1, vm->pc);
        } else {
            fprintf(stderr, "VM运行时错误: 未定义的标签 %s\n", op1);
            vm->running = 0;
            return -1;
        }
    }
    
    /* BRF label：条件为假时跳转 */
    /* 弹出栈顶的条件值：
     *   如果值为 0（假），跳转到指定标签
     *   如果值非 0（真），继续执行下一条指令 */
    else if (strcmp(instr, "BRF") == 0) {
        int cond = popStack(vm);            /* 弹出条件值 */
        if (cond == 0) {                    /* 条件为假 */
            int labelNum = getLabelNum(op1);
            if (labelNum >= 0 && vm->labelMap[labelNum] >= 0) {
                vm->pc = vm->labelMap[labelNum] + 1;
                if (vm->stepMode) printf("  → 条件为假，跳转到 %s\n", op1);
            } else {
                fprintf(stderr, "VM运行时错误: 未定义的标签 %s\n", op1);
                vm->running = 0;
                return -1;
            }
        } else {                            /* 条件为真，继续 */
            vm->pc++;
            if (vm->stepMode) printf("  → 条件为真，继续执行\n");
        }
    }
    
    /* ========== 函数调用指令 ========== */
    
    /**
     * CALL label：函数调用
     * 
     * 【执行流程】
     *   1. 查找函数入口标签的地址
     *   2. 将返回地址（当前 PC+1）保存到调用栈
     *   3. 跳转到函数入口处执行
     * 
     * 【返回地址管理】
     *   调用栈用于保存每次函数调用的返回地址
     *   支持多层嵌套调用（如 A 调 B，B 调 C）
     * 
     * 【参数传递】
     *   参数在 CALL 之前已通过 STO 指令存入参数变量
     *   CALL 指令只负责跳转和地址保存
     */
    else if (strcmp(instr, "CALL") == 0) {
        /* 查找函数入口命名标签 */
        int addr = findNamedLabel(vm, op1);
        if (addr >= 0) {
            /* 保存返回地址（当前 PC+1）到调用栈 */
            vm->callStack[vm->callStackPtr++] = vm->pc + 1;
            /* 跳转到函数入口（跳过 DEFLABEL 行） */
            vm->pc = addr + 1;
            if (vm->stepMode) printf("  → 调用函数 %s (返回地址=%d)\n", op1, vm->pc);
        } else {
            fprintf(stderr, "VM运行时错误: 未定义的函数 %s\n", op1);
            vm->running = 0;
            return -1;
        }
    }
    
    /**
     * RET：函数返回
     * 
     * 【功能】
     *   从当前函数返回到调用方
     *   恢复之前保存的返回地址
     * 
     * 【返回值约定】
     *   函数的返回值在执行 RET 时已经位于操作数栈顶
     *   RET 只恢复 PC，不碰栈，所以调用方在 RET 后
     *   可以直接从栈顶获取返回值
     * 
     * 【主函数返回】
     *   如果调用栈为空（主函数返回），则终止程序运行
     */
    else if (strcmp(instr, "RET") == 0) {
        if (vm->callStackPtr > 0) {
            /* 从调用栈恢复返回地址 */
            vm->pc = vm->callStack[--vm->callStackPtr];
            if (vm->stepMode) printf("  → 函数返回，回到指令 %d\n", vm->pc);
        } else {
            /* 没有调用栈（主函数 main 返回），程序结束 */
            vm->running = 0;
            vm->pc++;
            if (vm->stepMode) printf("  → 程序终止（主函数返回）\n");
            return 1;
        }
    }
    
    /* ========== 数组操作指令 ========== */
    
    /**
     * ARRAY name, size：声明数组
     * 
     * 【功能】
     *   在运行时注册一个新的数组，分配存储空间
     * 
     * 【执行流程】
     *   1. 创建一个数组描述符（name, size, baseIndex）
     *   2. baseIndex 设置为当前 varValueCount
     *   3. 在 varValues 中分配 size 个连续槽位，全部初始化为 0
     * 
     * 【存储模型】
     *   varValues: [ ... | arr[0] | arr[1] | ... | arr[N-1] | ... ]
     *                      ↑ baseIndex            ↑ baseIndex+size-1
     */
    else if (strcmp(instr, "ARRAY") == 0) {
        if (vm->arrayCount < VM_ARRAY_COUNT) {
            VMArrayDesc* arr = &vm->arrays[vm->arrayCount++];  /* 创建描述符 */
            strncpy(arr->name, op1, 63);          /* 设置数组名 */
            arr->name[63] = '\0';
            arr->size = atoi(op2);                  /* 设置数组大小 */
            arr->baseIndex = vm->varValueCount;     /* 记录起始位置 */
            
            /* 为数组元素预留空间，全部填 0 */
            while (vm->varValueCount < arr->baseIndex + arr->size) {
                vm->varValues[vm->varValueCount++] = 0;
            }
            
            if (vm->stepMode) printf("  → 数组 %s[%d] 已分配\n", op1, arr->size);
        }
        vm->pc++;
    }
    
    /**
     * ALOAD name：数组元素读取
     * 
     * 【功能】
     *   从数组中读取指定下标的元素值，压入栈顶
     * 
     * 【栈操作】
     *   栈：[index] → 弹出 index → 查找 arr[index] → 将结果压栈
     */
    else if (strcmp(instr, "ALOAD") == 0) {
        int index = popStack(vm);                       /* 弹出下标 */
        int value = getArrayElement(vm, op1, index);    /* 读取元素值 */
        pushStack(vm, value);                           /* 值压栈 */
        vm->pc++;
        if (vm->stepMode) printf("  → 数组读取 %s[%d] = %d\n", op1, index, value);
    }
    
    /**
     * ASTO name：数组元素写入
     * 
     * 【功能】
     *   将栈顶的值写入数组中指定下标的元素
     * 
     * 【栈操作】
     *   栈：[value, index] → 弹出 index → 弹出 value → arr[index] = value
     */
    else if (strcmp(instr, "ASTO") == 0) {
        int value = popStack(vm);                       /* 弹出要写入的值 */
        int index = popStack(vm);                       /* 弹出下标 */
        setArrayElement(vm, op1, index, value);         /* 写入数组 */
        vm->pc++;
        if (vm->stepMode) printf("  → 数组写入 %s[%d] = %d\n", op1, index, value);
    }
    
    /* ========== 未知指令处理 ========== */
    else {
        fprintf(stderr, "VM运行时错误: 未知指令 %s (pc=%d)\n", instr, currentPC);
        vm->running = 0;
        return -1;
    }

    return 0;  /* 正常执行完毕 */
}

/* ==========================================================
 *  主执行循环（Main Execution Loop）
 * ========================================================== */

/**
 * runVM — 虚拟机主执行循环
 * 
 * 【功能】
 *   这是虚拟机的入口函数，驱动整个执行过程
 * 
 * 【执行流程】
 *   1. 调用 buildLabelMap() 建立标签映射（第一遍扫描）
 *   2. （可选）打印标签映射信息（单步模式）
 *   3. 进入主循环，重复调用 stepVM() 执行指令
 *   4. 直到遇到 STOP、程序结束或执行步数超限
 *   5. 打印最终变量状态
 * 
 * 【安全机制】
 *   最大执行步数限制为 10000 步，防止死循环导致无限执行
 * 
 * 【调用时机】
 *   由 main.c 在完成词法分析、语法分析、代码生成后调用
 */
void runVM(VM* vm) {
    /* ---- 打印启动信息 ---- */
    printf("\n========================================\n");
    printf("   栈式抽象机执行开始\n");
    printf("========================================\n\n");

    /* ---- 第一遍扫描：建立标签映射 ---- */
    buildLabelMap(vm);

    /* ---- 单步模式：打印标签映射信息 ---- */
    if (vm->stepMode) {
        printf("数字标签映射:\n");
        for (int i = 0; i < VM_LABEL_COUNT; i++) {
            if (vm->labelMap[i] >= 0) {
                printf("  L%d → 指令 %d\n", i, vm->labelMap[i]);
            }
        }
        printf("命名标签映射:\n");
        for (int i = 0; i < vm->namedLabelCount; i++) {
            printf("  %s → 指令 %d\n", vm->namedLabels[i].name,
                   vm->namedLabels[i].address);
        }
        printf("\n");
    }

    /* ---- 进入主执行循环 ---- */
    vm->running = 1;    /* 确保运行标志为真 */
    int steps = 0;      /* 执行步数计数器 */

    /* 循环执行指令，直到程序停止或达到上限 */
    while (vm->running && steps < 10000) {
        int result = stepVM(vm);    /* 执行一条指令 */
        if (result != 0) break;     /* 返回非0表示程序终止或出错 */

        /* 单步模式：每次执行后打印栈状态 */
        if (vm->stepMode) {
            printStack(vm);
            printf("\n");
        }
        steps++;                    /* 步数+1 */
    }

    /* ---- 步数超限检查 ---- */
    if (steps >= 10000) {
        fprintf(stderr, "VM运行时错误: 执行步数超过上限(10000)\n");
    }

    /* ---- 打印执行统计和最终状态 ---- */
    printf("\n========================================\n");
    printf("   执行结束 (共 %d 步)\n", steps);
    printf("========================================\n");

    /* ---- 打印所有变量和数组的最终值 ---- */
    printVMVars(vm);
}
