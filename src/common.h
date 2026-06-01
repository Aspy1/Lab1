#ifndef COMMON_H
#define COMMON_H

#include <vector>
#include <string>
#include <fstream>
#include <iostream>
#include <sstream>
#include <chrono>
#include <iomanip>
#include <algorithm>
#include <climits>
#include <cstdio>
#include <cctype>

// 物品
struct Item {
    int id;
    int value;
    int weight;
    double ratio;  // value/weight，回溯和B&B排序用

    Item(int i = 0, int v = 0, int w = 0)
        : id(i), value(v), weight(w), ratio(w > 0 ? (double)v / w : 0.0) {}
};

// 数据集
struct Dataset {
    std::string name;       // 数据集名称
    std::string filepath;
    int n;                  // 物品数量
    int capacity;           // 背包容量
    std::vector<Item> items;
    long long total_weight;
    long long total_value;
    int known_optimal;      // -1 表示未知

    Dataset() : n(0), capacity(0), total_weight(0), total_value(0), known_optimal(-1) {}
};

// 单次实验结果
struct Result {
    std::string algorithm;
    std::string dataset_name;
    int n;
    int capacity;
    int optimal_value;
    double time_ms;
    long long nodes_explored;
    long long memory_bytes;
    bool timed_out;

    Result() : n(0), capacity(0), optimal_value(0), time_ms(0),
               nodes_explored(0), memory_bytes(0), timed_out(false) {}
};

// 高精度计时器
class Timer {
    using Clock = std::chrono::high_resolution_clock;
    Clock::time_point start_;
public:
    void tic() { start_ = Clock::now(); }
    double toc() const {
        auto end = Clock::now();
        return std::chrono::duration<double, std::milli>(end - start_).count();
    }
};

// ---- 字符串工具 ----

inline std::string trim(const std::string& s) {
    size_t b = 0, e = s.size();
    while (b < e && (s[b] == ' ' || s[b] == '\t' || s[b] == '\r' || s[b] == '\n')) b++;
    while (e > b && (s[e-1] == ' ' || s[e-1] == '\t' || s[e-1] == '\r' || s[e-1] == '\n')) e--;
    return s.substr(b, e - b);
}

inline std::string basename(const std::string& path) {
    size_t p = path.find_last_of("/\\");
    std::string name = (p != std::string::npos) ? path.substr(p + 1) : path;
    size_t dot = name.find_last_of('.');
    if (dot != std::string::npos) name = name.substr(0, dot);
    return name;
}

// ---- 数据集加载 ----

// FSU 格式：每个问题由 4 个文件组成
//   pXX_c.txt → 容量（单个数字）
//   pXX_w.txt → 重量（每行一个）
//   pXX_p.txt → 价值（每行一个）
//   pXX_s.txt → 最优解 (1=选/0=不选，每行一个）
inline Dataset loadFSUDataset(const std::string& base_dir, int problem_num) {
    Dataset ds;

    char prefix[64];
    snprintf(prefix, sizeof(prefix), "p%02d", problem_num);
    ds.name = prefix;
    ds.filepath = base_dir;

    auto read_ints = [](const std::string& path, std::vector<int>& out) {
        std::ifstream f(path);
        if (!f) return;
        int x;
        while (f >> x) out.push_back(x);
    };

    std::string c_path = base_dir + "/" + prefix + "_c.txt";
    std::string w_path = base_dir + "/" + prefix + "_w.txt";
    std::string p_path = base_dir + "/" + prefix + "_p.txt";
    std::string s_path = base_dir + "/" + prefix + "_s.txt";

    std::vector<int> caps;
    read_ints(c_path, caps);
    if (caps.empty()) { ds.n = 0; return ds; }
    ds.capacity = caps[0];

    std::vector<int> weights, values, solution;
    read_ints(w_path, weights);
    read_ints(p_path, values);
    read_ints(s_path, solution);

    ds.n = (int)std::min({weights.size(), values.size(), solution.size()});
    ds.items.reserve(ds.n);
    ds.total_weight = 0;
    ds.total_value = 0;
    ds.known_optimal = 0;

    for (int i = 0; i < ds.n; i++) {
        ds.items.emplace_back(i, values[i], weights[i]);
        ds.total_weight += weights[i];
        ds.total_value += values[i];
        if (solution[i] == 1) ds.known_optimal += values[i];
    }
    return ds;
}

// 通用格式（Unicauca 等）：第一行 "n W"，后续 n 行 "value weight"
inline Dataset loadDataset(const std::string& filepath) {
    Dataset ds;
    ds.filepath = filepath;
    ds.name = basename(filepath);

    std::ifstream fin(filepath);
    if (!fin) { ds.n = 0; return ds; }

    // 找到第一个非空行作为 n W
    std::string line;
    while (std::getline(fin, line)) {
        line = trim(line);
        if (!line.empty()) break;
    }
    if (line.empty()) { ds.n = 0; return ds; }

    {
        std::istringstream iss(line);
        if (!(iss >> ds.n >> ds.capacity)) { ds.n = 0; return ds; }
    }

    ds.items.reserve(ds.n);
    ds.total_weight = 0;
    ds.total_value = 0;

    int items_read = 0;
    while (items_read < ds.n && std::getline(fin, line)) {
        line = trim(line);
        if (line.empty()) continue;

        std::istringstream iss(line);
        int v, w;
        if (iss >> v >> w) {
            ds.items.emplace_back(items_read, v, w);
            ds.total_weight += w;
            ds.total_value += v;
            items_read++;
        }
    }

    ds.n = items_read;
    return ds;
}

// 加载最优值文件（如果存在）
inline int loadOptimalFile(const std::string& opt_path) {
    std::ifstream f(opt_path);
    if (!f) return -1;
    int opt;
    if (f >> opt) return opt;
    return -1;
}

// ---- 结果输出 ----

inline void printHeader() {
    std::cout << std::left
              << std::setw(14) << "Algorithm"
              << std::setw(24) << "Dataset"
              << std::setw(7) << "n"
              << std::setw(12) << "W"
              << std::setw(10) << "Optimal"
              << std::setw(12) << "Time(ms)"
              << std::setw(18) << "Nodes/States"
              << std::setw(14) << "Memory"
              << std::endl;
    std::cout << std::string(111, '-') << std::endl;
}

inline void printResult(const Result& r) {
    std::cout << std::left
              << std::setw(14) << r.algorithm
              << std::setw(24) << r.dataset_name
              << std::setw(7) << r.n
              << std::setw(12) << r.capacity
              << std::setw(10) << r.optimal_value
              << std::setw(12) << std::fixed << std::setprecision(2) << r.time_ms;

    if (r.timed_out && r.optimal_value > 0)
        std::cout << std::setw(18) << (std::to_string(r.nodes_explored) + " (T/O)");
    else if (r.timed_out)
        std::cout << std::setw(18) << "TIMEOUT";
    else
        std::cout << std::setw(18) << r.nodes_explored;

    if (r.memory_bytes > 0) {
        double mb = r.memory_bytes / (1024.0 * 1024.0);
        char buf[32];
        snprintf(buf, sizeof(buf), "%.1f MB", mb);
        std::cout << std::setw(14) << buf;
    } else {
        std::cout << std::setw(14) << "-";
    }

    std::cout << std::endl;
}

#endif // COMMON_H
