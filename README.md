# 跳表（Skip List）

用 C11 实现的跳表，支持查找、插入和删除，键为不重复的整数。可以调整晋升概率和最大层高，也可以替换随机数生成器和层高生成策略。

## 快速开始

安装 Make 和支持 C11 的编译器后，在项目根目录运行以下命令。

```sh
make test               # 两种跳表共用同一套正确性测试
make sanitize           # 检查内存访问错误和未定义行为
make -s benchmark       # 普通版（CSV 中标为 geometric）
make -s benchmark-span  # Span 版（CSV 中标为 span）
```

## 自定义性能测试

```sh
make build/benchmark build/benchmark_span
./build/benchmark      -n 10000 -p 0.3 -h 24 -s 42 --order-stats
./build/benchmark_span -n 10000 -p 0.3 -h 24 -s 42 --order-stats
./build/benchmark -p 0.5 --keys 10 -3 42 7
```

| 参数 | 含义 | 默认值 |
| --- | --- | --- |
| `-n` | 键的数量 | 100000 |
| `-p` | 晋升概率，取值范围为 0 到 1 | 依次测试 0.25、0.5、0.75 |
| `-h` | 最大层高，取值范围为 1 到 32 | 32 |
| `-s` | 跳表的随机种子 | 42 |

默认将 0 到 `n - 1` 的整数打乱后插入。要指定插入顺序，在命令末尾加上 `--keys`，然后依次列出互不重复的整数。程序会自动计算键的数量。如果同时指定 `-n`，它必须与实际数量一致。

CSV 每行记录参数、实际层高、节点平均高度和插入、查找、删除的 CPU 总耗时（毫秒）。加上 `--order-stats` 后，还会对同一批最多 1000 个查询键测量排名、按排名查找和区间计数，输出样本数和各项总耗时。

## 两种实现

编译时将 `skip_list_config.c` 与 `skip_list.c`（普通版）或 `span_skip_list.c`（Span 版）一起链接。两版共用接口和层高策略。普通版沿底层链表计数，Span 版在每条前向链接上记录跨过的底层步数。

- `skip_list_rank(list, x)` 返回严格小于 `x` 的键数，适用于不存在的键。
- `skip_list_select(list, i, &key)` 取从 0 开始的第 `i` 项，越界返回 `false`。
- `skip_list_range_count(list, low, high)` 统计闭区间内的键数，左端大于右端时返回 0。

[C 语言接口](skip_list.h) · [实现说明](Implementation.md)

## B+ 树节点对比

同一套 B+ 树支持跳表、单链表、线性扫描数组和二分查找数组。运行 `make test-bptree` 检查四种实现，运行 `make -s benchmark-bptree` 输出按阶数分组的 CSV。

[B+ 树接口](bptree.h) · [复杂度证明、实验方法与结果](BPlusTree.md)
