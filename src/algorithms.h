#ifndef ALGORITHMS_H
#define ALGORITHMS_H

#include "common.h"

// 动态规划求解 0/1 背包 —— O(n·W) 时间, O(W) 空间
Result solveDP(const Dataset& ds, double time_limit_sec = 300.0);

// 回溯法求解 0/1 背包 —— 含价值/重量比排序 + 分数背包上界剪枝
Result solveBacktrack(const Dataset& ds, double time_limit_sec = 300.0);

// 分支限界法求解 0/1 背包 —— 最佳优先搜索 (Best-First Search)
Result solveBranchBound(const Dataset& ds, double time_limit_sec = 300.0);

#endif
