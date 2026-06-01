#include "algorithms.h"
#include <iostream>
#include <iomanip>
#include <cstring>
#include <cstdlib>

// ---- 跨平台目录遍历 ----
#ifdef _WIN32
#include <windows.h>

std::vector<std::string> listDir(const std::string& dir) {
    std::vector<std::string> files;
    std::string pattern = dir + "\\*";
    WIN32_FIND_DATAA fd;
    HANDLE h = FindFirstFileA(pattern.c_str(), &fd);
    if (h == INVALID_HANDLE_VALUE) return files;
    do {
        std::string name = fd.cFileName;
        if (name == "." || name == "..") continue;
        files.push_back(name);
    } while (FindNextFileA(h, &fd));
    FindClose(h);
    return files;
}

bool isDir(const std::string& path) {
    DWORD attr = GetFileAttributesA(path.c_str());
    return (attr != INVALID_FILE_ATTRIBUTES) && (attr & FILE_ATTRIBUTE_DIRECTORY);
}

std::string pathJoin(const std::string& a, const std::string& b) {
    return a + "\\" + b;
}
#else
#include <dirent.h>
#include <sys/stat.h>

std::vector<std::string> listDir(const std::string& dir) {
    std::vector<std::string> files;
    DIR* dp = opendir(dir.c_str());
    if (!dp) return files;
    struct dirent* entry;
    while ((entry = readdir(dp))) {
        std::string name = entry->d_name;
        if (name == "." || name == "..") continue;
        files.push_back(name);
    }
    closedir(dp);
    return files;
}

bool isDir(const std::string& path) {
    struct stat st;
    return stat(path.c_str(), &st) == 0 && S_ISDIR(st.st_mode);
}

std::string pathJoin(const std::string& a, const std::string& b) {
    return a + "/" + b;
}
#endif

// ---- 用 法 ----
void printUsage(const char* prog) {
    std::cout << "用法:\n"
              << "  " << prog << " --datasets <数据集根目录>\n"
              << "  " << prog << " <单个数据集文件> [文件2 ...]\n"
              << "\n选项:\n"
              << "  --datasets <path>  数据集根目录（自动发现 FSU + Unicauca）\n"
              << "  --timeout <秒>      每个算法超时上限（默认300）\n"
              << "  --csv               输出 CSV 格式\n"
              << "  --small             仅跑小规模数据集（快速验证用）\n"
              << "  --help              显示帮助\n"
              << std::endl;
}

int main(int argc, char* argv[]) {
    if (argc < 2) {
        printUsage(argv[0]);
        return 1;
    }

    std::string datasets_root;
    std::vector<std::string> single_files;
    double timeout_sec = 300.0;
    bool csv_mode = false;
    bool small_only = false;

    // 解析命令行参数
    for (int i = 1; i < argc; i++) {
        if (std::strcmp(argv[i], "--help") == 0 || std::strcmp(argv[i], "-h") == 0) {
            printUsage(argv[0]);
            return 0;
        } else if (std::strcmp(argv[i], "--datasets") == 0 && i + 1 < argc) {
            datasets_root = argv[++i];
        } else if (std::strcmp(argv[i], "--timeout") == 0 && i + 1 < argc) {
            timeout_sec = std::stod(argv[++i]);
        } else if (std::strcmp(argv[i], "--csv") == 0) {
            csv_mode = true;
        } else if (std::strcmp(argv[i], "--small") == 0) {
            small_only = true;
        } else {
            single_files.push_back(argv[i]);
        }
    }

    // ---- 收集数据集 ----
    std::vector<Dataset> datasets;

    if (!datasets_root.empty()) {
        // FSU 数据集（4.1 Florida State University）
        std::string fsu_dir = datasets_root;
        // 尝试找到 FSU 目录
        for (auto& cand : {"4.1 Florida State University", "Florida State University"}) {
            std::string test = pathJoin(datasets_root, cand);
            if (isDir(test)) { fsu_dir = test; break; }
        }

        if (isDir(fsu_dir)) {
            auto entries = listDir(fsu_dir);
            int fsu_count = 0;
            for (const auto& e : entries) {
                // 匹配 pXX_c.txt
                if (e.size() >= 7 && e[0] == 'p' && e.substr(e.size() - 6) == "_c.txt") {
                    int num = std::stoi(e.substr(1, 2));
                    if (small_only && num > 4) continue;  // small mode: only p01-p04
                    Dataset ds = loadFSUDataset(fsu_dir, num);
                    if (ds.n > 0) {
                        datasets.push_back(ds);
                        fsu_count++;
                    }
                }
            }
            std::cout << "[FSU] 加载 " << fsu_count << " 个数据集" << std::endl;
        }

        // Unicauca 数据集（4.1 Unicauca University）
        std::string uni_dir = datasets_root;
        for (auto& cand : {"4.1 Unicauca University", "Unicauca University"}) {
            std::string test = pathJoin(datasets_root, cand);
            if (isDir(test)) { uni_dir = test; break; }
        }

        if (isDir(uni_dir)) {
            std::string inst_dir = pathJoin(uni_dir, "instances_01_KP");
            if (!isDir(inst_dir)) inst_dir = uni_dir;

            // low-dimensional
            std::string low_dir = pathJoin(inst_dir, "low-dimensional");
            std::string low_opt_dir = pathJoin(inst_dir, "low-dimensional-optimum");

            if (isDir(low_dir)) {
                auto entries = listDir(low_dir);
                int low_count = 0;
                for (const auto& e : entries) {
                    if (e[0] != 'f') continue;  // 只处理 f* 开头的文件
                    std::string fpath = pathJoin(low_dir, e);
                    if (isDir(fpath)) continue;
                    Dataset ds = loadDataset(fpath);
                    if (ds.n > 0) {
                        // 尝试加载最优值
                        std::string opt_path = pathJoin(low_opt_dir, e);
                        ds.known_optimal = loadOptimalFile(opt_path);
                        datasets.push_back(ds);
                        low_count++;
                        if (small_only && low_count >= 3) break;
                    }
                }
                std::cout << "[Unicauca low-dim] 加载 " << low_count << " 个数据集" << std::endl;
            }

            // large-scale
            if (!small_only) {
                std::string large_dir = pathJoin(inst_dir, "large_scale");
                std::string large_opt_dir = pathJoin(inst_dir, "large_scale-optimum");

                if (isDir(large_dir)) {
                    auto entries = listDir(large_dir);
                    int large_count = 0;
                    for (const auto& e : entries) {
                        if (e.substr(0, 6) != "knapPI") continue;
                        std::string fpath = pathJoin(large_dir, e);
                        if (isDir(fpath)) continue;
                        Dataset ds = loadDataset(fpath);
                        if (ds.n > 0) {
                            std::string opt_path = pathJoin(large_opt_dir, e);
                            ds.known_optimal = loadOptimalFile(opt_path);
                            datasets.push_back(ds);
                            large_count++;
                        }
                    }
                    std::cout << "[Unicauca large-scale] 加载 " << large_count << " 个数据集" << std::endl;
                }
            }
        }
    }

    // 单个文件模式
    for (const auto& f : single_files) {
        Dataset ds = loadDataset(f);
        if (ds.n > 0) datasets.push_back(ds);
    }

    if (datasets.empty()) {
        std::cerr << "错误：没有找到可加载的数据集。请检查路径。" << std::endl;
        return 1;
    }

    // 按 n 排序，方便观察规模变化
    std::sort(datasets.begin(), datasets.end(),
              [](const Dataset& a, const Dataset& b) { return a.n < b.n; });

    std::cout << "\n共计 " << datasets.size() << " 个数据集，每算法超时 "
              << timeout_sec << " 秒\n" << std::endl;

    // ---- 运行实验 ----
    std::vector<Result> all_results;

    for (const auto& ds : datasets) {
        std::cout << "[" << ds.name << "] n=" << ds.n
                  << " W=" << ds.capacity;
        if (ds.known_optimal >= 0)
            std::cout << " opt*=" << ds.known_optimal;
        std::cout << std::endl;

        all_results.push_back(solveDP(ds, timeout_sec));
        all_results.push_back(solveBacktrack(ds, timeout_sec));
        all_results.push_back(solveBranchBound(ds, timeout_sec));
    }

    // ---- 输出结果 ----
    std::cout << "\n";
    if (csv_mode) {
        std::cout << "Algorithm,Dataset,n,W,Optimal,Time_ms,Nodes,Memory_bytes,TimedOut,KnownOptimal\n";
        for (const auto& r : all_results) {
            // 找到对应数据集的 known_optimal
            int known = -1;
            for (const auto& ds : datasets) {
                if (ds.name == r.dataset_name) { known = ds.known_optimal; break; }
            }
            std::cout << r.algorithm << ","
                      << r.dataset_name << ","
                      << r.n << ","
                      << r.capacity << ","
                      << r.optimal_value << ","
                      << std::fixed << std::setprecision(2) << r.time_ms << ","
                      << r.nodes_explored << ","
                      << r.memory_bytes << ","
                      << (r.timed_out ? "1" : "0") << ","
                      << known << "\n";
        }
    } else {
        printHeader();
        for (const auto& r : all_results) {
            printResult(r);
        }
        std::cout << std::string(111, '-') << std::endl;
        std::cout << "T/O = 超时但返回了部分解; TIMEOUT = 超时且无解\n";
        std::cout << "DP 的 Nodes = 状态转移次数 / Backtrack 的 Nodes = 递归调用次数 / B&B 的 Nodes = 弹出节点数\n";
    }

    // ---- 按数据集汇总 ----
    if (!csv_mode) {
        std::cout << "\n========== 按数据集对比 ==========\n";
        for (const auto& ds : datasets) {
            std::cout << "\n[" << ds.name << "] n=" << ds.n << " W=" << ds.capacity;
            if (ds.known_optimal >= 0) std::cout << " 已知最优=" << ds.known_optimal;
            std::cout << "\n";

            for (const auto& r : all_results) {
                if (r.dataset_name == ds.name) {
                    std::cout << "  " << std::setw(10) << std::left << r.algorithm
                              << " value=" << std::setw(8) << r.optimal_value
                              << " time=" << std::setw(10) << std::fixed << std::setprecision(2) << r.time_ms << "ms"
                              << " nodes=" << r.nodes_explored;
                    if (ds.known_optimal >= 0 && r.optimal_value != ds.known_optimal)
                        std::cout << " ⚠ 与已知最优不符";
                    if (r.timed_out) std::cout << " (超时)";
                    std::cout << "\n";
                }
            }
        }
    }

    return 0;
}
