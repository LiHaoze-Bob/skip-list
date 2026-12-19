# 跳表与 B+ 树

用 C11 实现跳表和 B+ 树。Span 跳表记录每条链接跨过的底层步数，用于加速排名和区间计数。学习版（Learning-Augmented Skip List）根据历史查询频率提高热点键的层高，也可用于 B+ 树节点。

## 编译与测试

需要 Make 和支持 C11 的编译器。在项目根目录运行以下命令。

```sh
make test                  # 正确性测试
make sanitize              # 内存访问和未定义行为检查
make build/benchmark build/benchmark_span build/benchmark_bptree
```

## 运行实验

```sh
# 比较普通跳表与 Span 跳表的排名、按排名查找和区间计数
./build/benchmark      -n 10000 -p 0.5 --order-stats
./build/benchmark_span -n 10000 -p 0.5 --order-stats

# 比较 B+ 树节点中的跳表、单链表、线性查找数组和二分查找数组
./build/benchmark_bptree -n 30000 -m 1024 -r 3

# 在相同的热点查询下对比普通版与学习版
./build/benchmark        -n 100000 -p 0.5 --learned
./build/benchmark_bptree -n 30000 -m 1024 -r 3 --learned
```

`-n` 指定键数，`-p` 指定晋升概率，`-m` 指定 B+ 树阶数，`-r` 指定重复轮数。用 `--help` 查看全部参数。

`--learned` 用一批查询估计频率，再用另一批查询测试。两批查询都有约 80% 的概率从 8 个热点键中抽取。结果中带 `_learned` 后缀的行对应学习版。

结果以 CSV 输出，可在命令末尾加 `> results.csv` 保存。跳表报告各阶段总耗时（毫秒），B+ 树报告单次操作平均耗时（纳秒）。

## 在 B+ 树中接入学习增强跳表

用 `bpt_create_learned(阶数, 随机种子, 预测模型)` 创建树，增删查沿用原接口。创建前先填写 `SkipListPrediction` 的三个字段。

- `population` 是预计的不同键总数。
- `frequency` 返回每个键的预测查询占比，未知键返回 0。
- `context` 指向回调使用的数据，由调用方保管，需保持有效直到树销毁。

<details>
<summary>展开 C 示例和编译命令</summary>

下面用 4 个键创建一棵 3 阶 B+ 树，预计键 2 占查询量的 70%。

```c
#include "bptree.h"

static double frequency(int key, const void *context)
{
    const double *prob = context;
    return key >= 0 && key < 4 ? prob[key] : 0;
}

int main(void)
{
    const double prob[] = {0.1, 0.1, 0.7, 0.1};
    SkipListPrediction model = {.population = 4, .frequency = frequency, .context = prob};
    BPTree *tree = bpt_create_learned(3, 42, model);
    if (!tree) return 1;
    for (int key = 0; key < 4; ++key) {
        if (bpt_insert(tree, key) != BPT_INSERTED) {
            bpt_destroy(tree);
            return 1;
        }
    }
    bool found = bpt_contains(tree, 2);
    bpt_destroy(tree);
    return found ? 0 : 1;
}
```

将示例保存为项目根目录下的 `demo.c`，运行成功时退出码为 0。

```sh
cc -std=c11 demo.c bptree.c skip_list.c skip_list_config.c -o demo
./demo
```

</details>

[理论分析](theory.md) · [跳表实现](Implementation.md) · [B+ 树实验](BPlusTree.md) · [学习增强算法](https://arxiv.org/pdf/2402.10457)
