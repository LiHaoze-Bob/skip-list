# Experimental Evaluation and Discussion

## Experimental Methodology

Experiments were run on an Intel Core Ultra 5 225H workstation (14 logical processors, 3.69 GHz base clock, 18 MB shared L3 cache, 64-bit Windows). All C programs were compiled with MinGW-w64 GCC 8.1.0 using `-std=c11 -O2 -Wall -Wextra -Wpedantic`. Each workload phase was timed as a batch using the hardware monotonic timer `QueryPerformanceCounter` (100 ns resolution) and divided by the batch size `n` to obtain per-operation latency in nanoseconds (`ns/op`). Key generation, Fisher-Yates shuffling, structural validation (`bpt_validate`), and CSV logging ran outside the timed regions, and each run verified hit, miss, and deletion counts.

Five benchmark suites were executed across fixed random seeds (`42..51`):

1. **Suite 1 (Size Scaling)**: Measured `p = 0.5` for `n in {10^3, 3*10^3, 10^4, 3*10^4, 10^5, 3*10^5, 10^6, 3*10^6}` (`5` to `10` seeds), recording shuffled insertions of even keys `2i`, hit lookups on `2i`, miss lookups on odd keys `2i + 1`, and shuffled deletions.
2. **Suite 2 (Promotion Probability and Insertion Order)**: Varied `p in {1/8, 1/4, 1/e, 1/2, 3/4}` at `n = 5 * 10^5` (`10` seeds) and tested random, ascending, and descending insertion orders alongside a `p = 0` single-level list.
3. **Suite 3 (Order Statistics)**: Compared `1,000` `rank`, `select`, and `range_count` queries between `skip_list.c` and `span_skip_list.c` (`--order-stats`) for `n = 10^3` to `10^6`.
4. **Suite 4 (B+ Tree Intra-Node Backends)**: Evaluated `skip_list`, `linked_list`, `array_linear`, and `array_binary` at `n = 30,000` across nine orders `M in {16, 32, 64, 128, 256, 512, 1024, 2048, 4096}`, rotating backend execution order across seeds and verifying matching tree heights, splits, borrows, and merges.
5. **Suite 5 (Learning-Augmented Workloads)**: Evaluated frequency-guided tower promotion on an `80/20` hotspot workload (`80%` of queries directed to `8` hot keys estimated from a separate training batch via `--learned`) and on Zipfian query distributions (`s in {0.00, 0.80, 1.00, 1.37, 1.80}`) with exact, `4x` multiplicative-noisy, and reversed frequency estimates.

---

## Experimental Results

### 1. Core Skip List Scaling and Cache-Hierarchy Effects

Table 1 summarizes baseline skip list scaling from `n = 10^3` to `3 * 10^6` at `p = 0.5` (`experiments/results/scaling.csv`).

| Size `n` | Active Height | Mean Ptrs/Node | Insert (`ns/op`) | Find Hit (`ns/op`) | Find Miss (`ns/op`) | Delete (`ns/op`) | Find Hit / `log_2 n` (`ns`) |
| ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| 1,000 | 11.9 | 2.008 | 163.8 ± 16.5 | 84.6 ± 4.7 | 76.6 ± 5.0 | 104.0 ± 4.8 | 8.5 |
| 3,000 | 13.5 | 2.006 | 181.7 ± 18.9 | 104.0 ± 5.2 | 100.4 ± 9.7 | 129.7 ± 6.1 | 9.0 |
| 10,000 | 15.0 | 2.002 | 191.9 ± 7.5 | 128.8 ± 3.5 | 125.1 ± 6.1 | 150.9 ± 8.7 | 9.7 |
| 30,000 | 15.7 | 1.999 | 222.7 ± 8.6 | 170.9 ± 7.4 | 168.1 ± 7.2 | 186.2 ± 9.3 | 11.5 |
| 100,000 | 17.7 | 1.999 | 276.3 ± 15.5 | 236.4 ± 13.4 | 234.3 ± 14.4 | 242.1 ± 12.2 | 14.2 |
| 300,000 | 20.1 | 2.000 | 353.6 ± 36.4 | 343.8 ± 27.2 | 343.5 ± 24.3 | 373.0 ± 23.4 | 18.9 |
| 1,000,000 | 21.1 | 2.000 | 723.3 ± 12.5 | 640.5 ± 14.3 | 646.0 ± 17.0 | 865.3 ± 24.9 | 32.1 |
| 3,000,000 | 23.2 | 2.000 | 1235.1 ± 25.2 | 958.9 ± 37.9 | 950.5 ± 17.8 | 1403.0 ± 42.3 | 44.6 |

The average pointer count converges to `2.000` pointers per node across all input sizes, and active height grows logarithmically from `11.9` to `23.2`. Hit lookups and miss lookups show similar latency (`640.5 ns` and `646.0 ns` at `n = 10^6`), as both traverse the tower hierarchy down to level 0. For `n <= 10^5` (about `3.5 MB` working set, fitting in L2/L3 cache), the cost per binary log level stays between `8.5` and `14.2 ns`. For `n >= 10^6` (exceeding the 18 MB L3 cache), main-memory pointer dereferences increase the per-level cost to `32.1 ns` at `n = 10^6` and `44.6 ns` at `n = 3 * 10^6`. Insertion and deletion take `15%` to `46%` longer than lookup due to heap allocation and pointer updates.

### 2. Promotion Probability Trade-off and Input Order Invariance

Table 2 reports time and space metrics across promotion probabilities `p` at `n = 500,000` (`experiments/results/probability.csv`).

| Promotion `p` | Theory `1/(1-p)` | Measured Ptrs/Node | Active Height | Insert (`ns/op`) | Find Hit (`ns/op`) | Delete (`ns/op`) |
| ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| 0.125 (`1/8`) | 1.1429 | 1.1428 | 7.3 | 636.6 | 1006.1 | 908.7 |
| 0.250 (`1/4`) | 1.3333 | 1.3334 | 10.1 | 485.4 | 523.8 | 611.6 |
| 0.368 (`1/e`) | 1.5820 | 1.5816 | 13.9 | **462.8** | 451.9 | **544.2** |
| 0.500 (`1/2`) | 2.0000 | 2.0002 | 20.6 | 466.6 | **449.4** | 547.3 |
| 0.750 (`3/4`) | 4.0000 | 3.9976 | 32.0 | 598.5 | 668.9 | 710.5 |

Measured pointer density matches `1 / (1 - p)` within `0.1%`. The lowest lookup latencies appear at `p = 0.50` (`449.4 ns`, `2.000` pointers/node) and `p = 1/e` (`451.9 ns`, `1.582` pointers/node). Setting `p = 0.25` uses `1.333` pointers per node (`33%` fewer pointers than `p = 0.50`) with a `523.8 ns` lookup latency. Across insertion orders (`experiments/results/input_order.csv`), random (`457.9 ns`), ascending (`355.0 ns`), and descending (`382.7 ns`) inputs all maintain logarithmic lookup time at `n = 5 * 10^5`, whereas a single-level list (`p = 0`) takes `60,898 ns` at `n = 20,000`. Sequential `malloc` allocation during sorted insertion places adjacent keys on nearby memory pages, reducing subsequent lookup latency by `16%` to `22%`.

### 3. Order-Statistic Queries: Baseline vs. Span Skip List

In the baseline skip list (`experiments/results/span_vs_plain.csv`), `rank` and `select` grow linearly with `n`, increasing from `511 ns` at `n = 10^3` to a mean of `90.58 ms` (`72.41 ms` median) per query at `n = 10^6`. In `span_skip_list.c`, `rank`, `select`, and `range_count` take `1.02 us`, `0.42 us`, and `0.60 us` mean latency at `n = 10^6`, yielding an **88,847x** speedup on `rank` and a **174,184x** speedup on `select`. Storing a `size_t` span alongside each pointer increases link size from `8 B` to `16 B` and adds `30%` to `40%` median latency to base dictionary operations at `n = 10^6` (`685` to `894 ns` for Insert; `615` to `807 ns` for Find).

### 4. B+ Tree Intra-Node Backends Across Order `M`

Table 3 compares the four B+ tree node backends at `n = 30,000` from `M = 16` (`h = 5`) to `M = 4,096` (`h = 2`) (`experiments/results/bptree.csv`).

| Order `M` | Height | Backend | Insert (`ns`) | Find Hit (`ns`) | Find Miss (`ns`) | Delete (`ns`) |
| ---: | ---: | --- | ---: | ---: | ---: | ---: |
| 16 | 5 | `skip_list` | 298.2 | 228.4 | 226.2 | 315.8 |
| 16 | 5 | `linked_list` | 250.1 | 211.2 | 217.6 | 254.8 |
| 16 | 5 | `array_linear` | **116.7** | **91.3** | **89.8** | **128.2** |
| 16 | 5 | `array_binary` | 144.6 | 124.0 | 124.3 | 156.0 |
| 64 | 3 | `skip_list` | 241.3 | 196.7 | 185.8 | 251.9 |
| 64 | 3 | `linked_list` | 307.5 | 341.6 | 334.9 | 375.8 |
| 64 | 3 | `array_linear` | **92.5** | **64.7** | **63.3** | **99.2** |
| 64 | 3 | `array_binary` | 124.8 | 101.3 | 99.7 | 130.3 |
| 256 | 2 | `skip_list` | 216.4 | 172.6 | 169.4 | 213.6 |
| 256 | 2 | `linked_list` | 672.6 | 985.8 | 963.2 | 905.8 |
| 256 | 2 | `array_linear` | **106.3** | **77.8** | **78.5** | **113.9** |
| 256 | 2 | `array_binary` | 122.2 | 92.8 | 91.2 | 126.2 |
| 512 | 2 | `skip_list` | 194.3 | 156.9 | 159.4 | 188.6 |
| 512 | 2 | `linked_list` | 1022.6 | 1548.8 | 1544.2 | 1432.3 |
| 512 | 2 | `array_linear` | 133.1 | 91.4 | 92.4 | 148.5 |
| 512 | 2 | `array_binary` | **126.7** | **87.6** | **87.0** | **135.4** |
| 1024 | 2 | `skip_list` | 193.3 | 152.6 | 151.1 | 185.8 |
| 1024 | 2 | `linked_list` | 1868.3 | 3122.0 | 3089.4 | 2726.2 |
| 1024 | 2 | `array_linear` | 214.7 | 154.8 | 152.3 | 247.6 |
| 1024 | 2 | `array_binary` | **167.4** | **88.2** | **85.9** | **176.6** |
| 4096 | 2 | `skip_list` | **187.5** | 145.0 | 141.7 | **183.7** |
| 4096 | 2 | `linked_list` | 6864.8 | 12132.8 | 11828.7 | 11006.3 |
| 4096 | 2 | `array_linear` | 670.9 | 506.8 | 537.6 | 837.7 |
| 4096 | 2 | `array_binary` | 369.3 | **87.5** | **87.3** | 391.6 |

1. **Order-Independent Lookup in Skip-List Nodes**: As `M` increases `256x` from `16` to `4,096`, `skip_list` hit latency changes from `228.4 ns` to `145.0 ns` as shallower trees require fewer inter-node transitions. Over the same range, `linked_list` hit latency grows linearly with `M` to `12,132.8 ns`.
2. **Contiguous Array Locality at Small Orders (`M <= 256`)**: A 64-byte cache line holds four contiguous 16-byte `Entry` records. From `M = 16` to `256`, `array_linear` achieves the lowest latency across all four operations, reaching `64.7 ns` for Find at `M = 64` through sequential cache-line prefetching.
3. **Update Crossover at Large Orders (`M >= 1,024`)**: At large orders, `array_binary` achieves the lowest lookup latency (`87.5 ns` at `M = 4,096`), while its update cost rises due to `Theta(M)` `memmove` shifts. The update latency curves cross near `M = 1,024`. At `M = 4,096`, `skip_list` nodes complete `Insert` in `187.5 ns` versus `369.3 ns` for `array_binary` (**49.2% faster**) and `Delete` in `183.7 ns` versus `391.6 ns` (**53.1% faster**).

### 5. Learning-Augmented Skip Lists and Learned B+ Tree Nodes

Table 4 reports lookup performance for frequency-guided tower heights (`experiments/results/learned_skiplist.csv`, `learned_bptree.csv`, `learned.csv`).

| Structure | Workload / Setting | Base (`ns`) | Learned (`ns`) | Speedup | Space / Detail |
| --- | --- | ---: | ---: | ---: | --- |
| Skip List (`--learned`) | `n = 10,000, p = 0.5` | 41.1 | **31.8** | **1.29x** | `2.002 -> 2.207` ptrs/node |
| Skip List (`--learned`) | `n = 100,000, p = 0.5` | 72.7 | **51.2** | **1.42x** | `1.999 -> 2.199` ptrs/node |
| Skip List (`--learned`) | `n = 1,000,000, p = 0.5` | 231.5 | **192.5** | **1.20x** | `2.000 -> 2.199` ptrs/node |
| Span List (`--learned`) | `n = 100,000, p = 0.5` | 93.6 | **71.0** | **1.32x** | Supports `O(log n)` rank/select |
| B+ Tree (`--learned`) | `M = 16 (h = 5)` | 116.8 | **109.2** | **1.07x** | Miss: `121.1 ns` (5-lvl cap) |
| B+ Tree (`--learned`) | `M = 512 (h = 2)` | 78.6 | **64.5** | **1.22x** | Miss: `84.9 ns` (10-lvl cap) |
| B+ Tree (`--learned`) | `M = 4096 (h = 2)` | 79.7 | **57.9** | **1.38x** | Miss: `78.6 ns` (13-lvl cap) |
| Skip List (Zipfian) | `s = 1.37` (CAIDA) | 67.0 | **39.1** | **1.71x** | `30.1 -> 9.3` checks (`H = 5.8`) |
| Skip List (Zipfian) | `s = 1.80` (Exact / Noisy) | 41.8 | **16.8 / 18.0** | **2.48x** | Reversed: `41.9 ns` (`31.3` checks) |

On the `80/20` hotspot workload (`--learned`), promoting hot keys increases average pointer density by `0.20` pointers per node (`1.999` to `2.199`) and reduces standalone lookup latency at `n = 10^5` from `72.7 ns` to `51.2 ns` (**1.42x** speedup). In B+ trees (`bpt_create_learned`), lookup speedup rises from `1.07x` at `M = 16` to **1.38x** at `M = 4,096` (`79.7` to `57.9 ns`), with a miss latency of `78.6 ns`. On Zipfian workloads (`n = 10^5`), the learning-augmented skip list reduces average key comparisons from `30.1` to `9.30` at `s = 1.37` (**1.71x** speedup) and `5.14` at `s = 1.80` (**2.48x** speedup, `41.8` to `16.8 ns`). With `4x` multiplicative noise at `s = 1.80`, lookup latency is `18.0 ns`; with reversed frequency predictions, lookup performs `31.25` comparisons (`41.9 ns`), maintaining `O(log n)` time.

---

## Discussion and Conclusion

Randomized tower promotion provides `O(log n)` expected time for search, insertion, and deletion across arbitrary key arrival orders. In memory, practical latency depends jointly on comparison count and cache locality. Individual heap allocation places skip list nodes at non-contiguous addresses, so per-level traversal cost increases from `8.5 ns` in L2/L3 cache (`n = 10^3`) to `44.6 ns` in main DRAM (`n = 3 * 10^6`). Across promotion probabilities, `p in [0.25, 0.50]` balances traversal depth against pointer footprint, keeping average space between `1.33` and `2.00` pointers per node.

Recording level-0 link spans extends skip lists to `O(log n)` order-statistic queries (`88,847x` faster `rank` at `n = 10^6`) with a `30%` to `40%` latency overhead on base updates, matching the design used in Redis sorted sets. When skip lists implement B+ tree nodes, tree height `O(log_M n)` and intra-node search cost `O(log M)` combine to yield `M`-independent `O(log n)` lookup time across orders `M = 16` to `4,096`. Contiguous array nodes provide the lowest latency at small and medium orders (`M <= 512`) due to cache-line packing and sequential prefetching. Skip-list nodes provide faster updates in wide nodes (`M >= 1,024`) through `O(1)` local pointer splicing and `O(log M)` multi-level `join` merging, and frequency-guided tower heights (`bpt_create_learned`) further reduce skewed lookup latency by `1.38x` at `M = 4,096`.
