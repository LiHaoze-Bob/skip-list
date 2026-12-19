# 跳表与 B+ 树

需要 Make 和支持 C11 的编译器。在项目根目录运行 `make test` 检查正确性，运行 `make sanitize` 检查内存访问和未定义行为。

## 运行默认实验

```sh
make -s benchmark         # 普通跳表
make -s benchmark-span    # Span 跳表
make -s benchmark-bptree  # B+ 树节点对比
```

结果以 CSV 输出到终端。在命令末尾加 `> results.csv` 可保存到文件。

## 对比普通跳表和 Span 跳表

两版默认测量插入、查找和删除。Span 额外记录每条链接跨过的元素数。用相同参数加上 `--order-stats`，可比较排名、按排名查找和区间计数的耗时。

```sh
make build/benchmark build/benchmark_span
./build/benchmark      -n 10000 -p 0.5 -s 42 --order-stats > build/plain.csv
./build/benchmark_span -n 10000 -p 0.5 -s 42 --order-stats > build/span.csv
```

`-n` 指定键数，`-p` 指定晋升概率，`-s` 指定随机种子。对比两份 CSV 中的 `rank_ms`、`select_ms` 和 `range_count_ms`，每项为最多 1000 次查询的总耗时（毫秒）。

## 对比 B+ 树节点

```sh
make build/benchmark_bptree
./build/benchmark_bptree -n 30000 -m 4096 -r 3 -s 42 > build/bptree.csv
```

`-m` 指定阶数，省略时依次测试 16、128、1024、4096 阶。`-r` 指定重复轮数。每轮对比跳表、单链表、顺序扫描数组和二分查找数组，耗时单位为纳秒/次。

[跳表实现说明](Implementation.md) · [B+ 树复杂度证明与实验结果](BPlusTree.md)
