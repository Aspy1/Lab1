#include "algorithms.h"
#include <queue>
#include <numeric>

// ============================================================
// 内部工具：分数背包上界（Dantzig bound）
// 假设 items 已按 value/weight 降序排列
// ============================================================
static double computeBound(const std::vector<Item>& items, int idx,
                           long long cur_value, long long cur_weight,
                           int capacity) {
    if (cur_weight >= capacity) return 0.0;

    double bound = (double)cur_value;
    long long remaining = capacity - cur_weight;

    for (int i = idx; i < (int)items.size(); i++) {
        if (items[i].weight <= remaining) {
            remaining -= items[i].weight;
            bound += items[i].value;
        } else {
            bound += items[i].ratio * remaining;
            break;
        }
    }
    return bound;
}

// ============================================================
// 动态规划 —— 1D 滚动数组
// O(n·W) 时间, O(W) 空间
// ============================================================
Result solveDP(const Dataset& ds, double time_limit_sec) {
    Result res;
    res.algorithm = "DP";
    res.dataset_name = ds.name;
    res.n = ds.n;
    res.capacity = ds.capacity;

    int W = ds.capacity;

    // W > 10^7 时 DP 数组过大，标记不适用
    if (W > 10000000) {
        res.optimal_value = -1;
        res.timed_out = true;
        res.nodes_explored = 0;
        res.memory_bytes = 0;
        return res;
    }

    Timer timer;
    timer.tic();

    std::vector<int> dp(W + 1, 0);
    long long states = 0;

    for (int i = 0; i < ds.n; i++) {
        int w = ds.items[i].weight;
        int v = ds.items[i].value;
        for (int j = W; j >= w; j--) {
            if (dp[j - w] + v > dp[j]) {
                dp[j] = dp[j - w] + v;
            }
            states++;
        }
        // 每 100 个物品检查一次超时
        if (i % 100 == 0 && timer.toc() > time_limit_sec * 1000.0) {
            res.timed_out = true;
            res.time_ms = timer.toc();
            res.optimal_value = dp[W];
            res.nodes_explored = states;
            res.memory_bytes = sizeof(int) * (W + 1);
            return res;
        }
    }

    res.time_ms = timer.toc();
    res.optimal_value = dp[W];
    res.nodes_explored = states;
    res.memory_bytes = sizeof(int) * (W + 1);
    return res;
}

// ============================================================
// 回溯法 —— 递归 + 上界剪枝
// ============================================================
namespace {

struct BacktrackCtx {
    const std::vector<Item>* items;
    int capacity;
    long long nodes;
    int best_value;
    Timer* timer;
    double time_limit_ms;
    bool timeout;
};

void backtrack(int idx, long long cur_val, long long cur_wt, BacktrackCtx& ctx) {
    ctx.nodes++;

    // 每 10000 个节点检查一次超时
    if (ctx.nodes % 10000 == 0 && ctx.timer->toc() > ctx.time_limit_ms) {
        ctx.timeout = true;
        return;
    }

    // 更新最优
    if (cur_val > ctx.best_value) {
        ctx.best_value = (int)cur_val;
    }

    if (idx >= (int)ctx.items->size()) return;

    // 上界剪枝
    double bound = computeBound(*ctx.items, idx, cur_val, cur_wt, ctx.capacity);
    if (bound <= ctx.best_value) return;

    // 分支1：不选当前物品
    backtrack(idx + 1, cur_val, cur_wt, ctx);
    if (ctx.timeout) return;

    // 分支2：选当前物品（放得下才进）
    int w = (*ctx.items)[idx].weight;
    int v = (*ctx.items)[idx].value;
    if (cur_wt + w <= ctx.capacity) {
        backtrack(idx + 1, cur_val + v, cur_wt + w, ctx);
    }
}

} // anonymous namespace

Result solveBacktrack(const Dataset& ds, double time_limit_sec) {
    Result res;
    res.algorithm = "Backtrack";
    res.dataset_name = ds.name;
    res.n = ds.n;
    res.capacity = ds.capacity;

    // 按价值/重量比降序排序（深拷贝）
    std::vector<Item> sorted = ds.items;
    std::sort(sorted.begin(), sorted.end(),
              [](const Item& a, const Item& b) { return a.ratio > b.ratio; });

    // 极小优化：全部物品都放得下则直接返回
    if (ds.total_weight <= ds.capacity) {
        res.optimal_value = (int)ds.total_value;
        res.time_ms = 0;
        res.nodes_explored = 1;
        return res;
    }

    Timer timer;
    timer.tic();

    BacktrackCtx ctx;
    ctx.items = &sorted;
    ctx.capacity = ds.capacity;
    ctx.nodes = 0;
    ctx.best_value = 0;
    ctx.timer = &timer;
    ctx.time_limit_ms = time_limit_sec * 1000.0;
    ctx.timeout = false;

    backtrack(0, 0, 0, ctx);

    res.time_ms = timer.toc();
    res.optimal_value = ctx.best_value;
    res.nodes_explored = ctx.nodes;
    res.timed_out = ctx.timeout;
    res.memory_bytes = 0;  // 回溯法额外内存可忽略
    return res;
}

// ============================================================
// 分支限界法 —— 优先队列 + 最佳优先搜索
// ============================================================
Result solveBranchBound(const Dataset& ds, double time_limit_sec) {
    Result res;
    res.algorithm = "B&B";
    res.dataset_name = ds.name;
    res.n = ds.n;
    res.capacity = ds.capacity;

    // 按价值/重量比降序排序
    std::vector<Item> sorted = ds.items;
    std::sort(sorted.begin(), sorted.end(),
              [](const Item& a, const Item& b) { return a.ratio > b.ratio; });

    // 全部放得下则直接返回
    if (ds.total_weight <= ds.capacity) {
        res.optimal_value = (int)ds.total_value;
        res.time_ms = 0;
        res.nodes_explored = 1;
        return res;
    }

    Timer timer;
    timer.tic();

    struct Node {
        int level;
        long long value;
        long long weight;
        double bound;
        bool operator<(const Node& o) const { return bound < o.bound; }  // max-heap
    };

    std::priority_queue<Node> pq;
    long long popped = 0;
    int best_value = 0;

    // 根节点
    Node root;
    root.level = 0;
    root.value = 0;
    root.weight = 0;
    root.bound = computeBound(sorted, 0, 0, 0, ds.capacity);
    pq.push(root);

    while (!pq.empty()) {
        if (timer.toc() > time_limit_sec * 1000.0) {
            res.timed_out = true;
            break;
        }

        Node node = pq.top();
        pq.pop();
        popped++;

        // 上界不够优则跳过
        if (node.bound <= best_value) continue;
        if (node.level >= ds.n) {
            if (node.value > best_value) best_value = (int)node.value;
            continue;
        }

        int w = sorted[node.level].weight;
        int v = sorted[node.level].value;

        // 分支1：选当前物品
        long long new_wt = node.weight + w;
        if (new_wt <= ds.capacity) {
            long long new_val = node.value + v;
            if (new_val > best_value) best_value = (int)new_val;

            double bd = computeBound(sorted, node.level + 1, new_val, new_wt, ds.capacity);
            if (bd > best_value) {
                pq.push({node.level + 1, new_val, new_wt, bd});
            }
        }

        // 分支2：不选当前物品
        double bd = computeBound(sorted, node.level + 1, node.value, node.weight, ds.capacity);
        if (bd > best_value) {
            pq.push({node.level + 1, node.value, node.weight, bd});
        }
    }

    res.time_ms = timer.toc();
    res.optimal_value = best_value;
    res.nodes_explored = popped;
    res.memory_bytes = 0;
    return res;
}
