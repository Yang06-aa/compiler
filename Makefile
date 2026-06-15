CC = gcc
CFLAGS = -Wall -Wextra -std=c99 -g
TARGET = compiler
OBJS = main.o lexer.o parser.o symbol.o codegen.o vm.o

.PHONY: all clean test

all: $(TARGET)

$(TARGET): $(OBJS)
	$(CC) $(CFLAGS) -o $@ $^

%.o: %.c
	$(CC) $(CFLAGS) -c -o $@ $<

lexer.o: lexer.c lexer.h
parser.o: parser.c parser.h lexer.h
symbol.o: symbol.c symbol.h
codegen.o: codegen.c codegen.h parser.h
vm.o: vm.c vm.h codegen.h
main.o: main.c lexer.h parser.h codegen.h vm.h

test: $(TARGET)
	@echo "===== 测试1: 词法错误样例 ====="
	./$(TARGET) test/test1_lexical_error.txt 2>&1
	@echo ""
	@echo "===== 测试2: 缺少ID错误 ====="
	./$(TARGET) test/test2_missing_id.txt 2>&1
	@echo ""
	@echo "===== 测试3: 无错误样板 ====="
	./$(TARGET) test/test3_valid.txt 2>&1
	@echo ""
	@echo "===== 测试4: 算术表达式 ====="
	./$(TARGET) test/test4_arithmetic.txt -r 2>&1
	@echo ""
	@echo "===== 测试5: if-else控制流 ====="
	./$(TARGET) test/test5_complete.txt -r 2>&1
	@echo ""
	@echo "===== 测试6: 多错误检测 ====="
	./$(TARGET) test/test6_errors.txt 2>&1
	@echo ""
	@echo "===== 测试7: for循环 ====="
	./$(TARGET) test/test7_for_loop.txt -r 2>&1
	@echo ""
	@echo "===== 测试8: while循环 ====="
	./$(TARGET) test/test8_while_loop.txt -r 2>&1
	@echo ""
	@echo "===== 测试9: 综合测试 ====="
	./$(TARGET) test/test9_comprehensive.txt -r 2>&1
	@echo ""
	@echo "===== 测试10: 全部新功能综合测试 ====="
	./$(TARGET) test/test_all_features.txt -r 2>&1

clean:
	rm -f $(OBJS) $(TARGET)
