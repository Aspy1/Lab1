# 数据集下载说明

## 来源

0/1 背包问题数据集来自：
<https://github.com/TJU-NSL/Datasets-Course>

## 下载方式

```bash
# 克隆整个数据集仓库
git clone https://github.com/TJU-NSL/Datasets-Course.git temp
# 复制 0/1 背包相关数据集
cp temp/01-knapsack/*.txt ./datasets/
# 清理
rm -rf temp
```

或直接从 GitHub 网页下载单个文件放入此目录。

## 数据集概况

| 来源 | 数量 | 规模范围 |
|------|------|---------|
| Florida State University | 8 | 小~大 |
| Unicauca University | 31 | 小~大 |

## 实验时推荐选 5-6 个覆盖不同规模：

- 小规模 (n<100, W<1000): 3 个算法都应秒出
- 中等规模 (n 100~1000, W 1000~50000): 回溯可能吃力，DP 和 B&B 正常
- 大规模 (n>1000, W>50000): 回溯大概率超时，DP 看 W 大小，B&B 看实例特性

选数据时注意覆盖 **W 大 n 小**（测剪枝效果）和 **W 小 n 大**（测 DP 优势）两种场景。
