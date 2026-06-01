CXX      ?= g++
CXXFLAGS ?= -std=c++11 -O2 -Wall

SRC  = src/main.cpp src/algorithms.cpp
OBJ  = $(SRC:.cpp=.o)
BIN  = knapsack_compare

.PHONY: all clean run-test

all: $(BIN)

$(BIN): $(OBJ) src/common.h src/algorithms.h
	$(CXX) $(CXXFLAGS) -o $@ $(OBJ)

%.o: %.cpp src/common.h src/algorithms.h
	$(CXX) $(CXXFLAGS) -c -o $@ $<

# 快速自测：编译后用一个简单例子验证三个算法输出一致
run-test: $(BIN)
	@echo "1 10" > /tmp/test_knap.txt
	@echo "60 10" >> /tmp/test_knap.txt
	@echo "50 5" >> /tmp/test_knap.txt
	@echo "40 4" >> /tmp/test_knap.txt
	@echo "30 3" >> /tmp/test_knap.txt
	@echo "20 2" >> /tmp/test_knap.txt
	./$(BIN) /tmp/test_knap.txt --timeout 10
	@rm /tmp/test_knap.txt

clean:
	rm -f $(OBJ) $(BIN)

# Windows 用户如果没有 make，可以直接用以下命令编译：
#   g++ -std=c++11 -O2 -o knapsack_compare.exe src/main.cpp src/algorithms.cpp
# 然后运行：
#   ./knapsack_compare.exe --datasets "D:/ClaudeCoding/算法大作业/Datasets-Course" --small
# 完整实验：
#   ./knapsack_compare.exe --datasets "D:/ClaudeCoding/算法大作业/Datasets-Course" --csv > results.csv
