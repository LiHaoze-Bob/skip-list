# 跳表与 B+ 树

用 C11 实现跳表和 B+ 树。Span 跳表记录每条链接跨过的底层步数，用于加速排名和区间计数。学习版（Learning-Augmented Skip List）根据历史查询频率提高热点键的层高，也可用于 B+ 树节点。

## 编译与测试

需要 Make 和支持 C11 的编译器。在项目根目录运行以下命令。

```sh
make test                  # 正确性测试
make sanitize              # 内存访问和未定义行为检查
make build/benchmark build/benchmark_span build/benchmark_bptree build/benchmark_learned
```

## 运行实验

```sh
# 比较普通跳表与 Span 跳表的排名、按排名查找和区间计数
./build/benchmark      -n 10000 -p 0.5 --order-stats
./build/benchmark_span -n 10000 -p 0.5 --order-stats

# 跳表：在相同热点查询下对比普通版与学习版
./build/benchmark -n 100000 -p 0.5 --learned

# B+ 树：对比跳表、单链表、线性查找数组和二分查找数组
./build/benchmark_bptree -n 30000 -m 1024 -r 3

# B+ 树：加上 --learned，对比普通跳表节点与学习增强跳表节点
./build/benchmark_bptree -n 30000 -m 1024 -r 3 --learned

# 学习增强跳表：对比不同 Zipfian 偏斜度及噪声/反向预测下的查找开销
./build/benchmark_learned -n 100000 -q 300000 -r 5

# 批量运行全部实验套件并生成图表（输出至 experiments/results/ 与 experiments/figures_report/）
python3 experiments/run_all_benchmarks.py
python3 experiments/plot_results.py
```

`-n` 指定键数，`-p` 指定晋升概率，`-m` 指定 B+ 树阶数，`-r` 指定重复轮数。用 `--help` 查看全部参数。

`--learned` 用一批查询估计频率，再用另一批查询测试。两批查询都有约 80% 的概率从 8 个热点键中抽取。结果中带 `_learned` 后缀的行对应学习版。

结果以 CSV 输出，可在命令末尾加 `> results.csv` 保存。跳表报告各阶段总耗时（毫秒），B+ 树报告单次操作平均耗时（纳秒）。

[理论分析](theory.md) · [跳表实现](Implementation.md) · [B+ 树实验](BPlusTree.md) · [实验结果与讨论](Experiments_and_Discussion.md) · [学习增强算法](https://arxiv.org/pdf/2402.10457)
