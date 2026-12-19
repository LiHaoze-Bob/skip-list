## Implementation

### Node layout and random height

The C11 implementation stores a set of distinct `int` keys. Each node holds one key and a flexible array of forward pointers. A node of height *h* has pointers at levels 0 through *h* − 1. Level 0 links every key in strictly increasing order. Each higher level links the subset of nodes tall enough to reach it.

The head has room for the configured maximum height, which ranges from 1 to 32. Searches compare only the keys of its successors, so both `INT_MIN` and `INT_MAX` are valid keys. An empty list starts with one active level and a null forward pointer.

`skip_list_create(seed)` uses xorshift32, a maximum height of 32 and a promotion probability of 0.5. The default policy counts trailing zero bits in one random word. For example, a word ending in binary `100` gives height 3. A zero seed starts xorshift32 at 1. This preserves the original tower layout for a given insertion sequence.

### Configuration and experiments

To compare promotion probabilities, start with the default configuration and select the same sampling method for every run.

```c
SkipListConfig config = skip_list_default_config(42);
config.max_height = 16;
config.p = 0.25;
config.height = skip_list_geometric_height;
SkipList *list = skip_list_create_with_config(&config);
if (list != NULL) {
    skip_list_insert(list, 10);
    skip_list_destroy(list);
}
```

Each list copies its configuration and owns its 32-bit random state. The `random` callback updates that state and returns a 32-bit word. The `height` callback receives the key, configuration and state. It can draw words through `config->random(state)` or choose a height directly from the key. An out-of-range height returns `SKIP_LIST_INVALID_HEIGHT`. Only a successful insertion commits the updated random state.

`skip_list_geometric_height` promotes while the next random word is below *p* × 2³² and the height is below the cap. The default policy delegates to this sampler for probabilities other than 0.5. Valid probabilities include both endpoints. At 0 every node stays at level 0, and at 1 every node reaches the cap. Invalid configurations and allocation failures cause creation to return `NULL`.

By default, `make -s benchmark` runs three probabilities (0.25, 0.5 and 0.75) on the same 100,000 distinct keys. To run a single configuration, build the driver and pass the key count, promotion probability, height limit and skip list seed on the command line.

```sh
make build/benchmark
./build/benchmark -n 100000 -p 0.3 -h 24 -s 42 > results.csv
./build/benchmark -p 0.5 --keys 10 -3 42 7
```

The default workload shuffles the integers from 0 through *n* − 1. The optional final argument `--keys` supplies distinct integers in insertion order. It sets *n* automatically, and an explicit `-n` must match the number of keys. The driver shuffles successful lookups independently of the skip list seed and deletes keys in insertion order. All runs use the per-level sampler, including at *p* = 0.5. Times are total CPU milliseconds per phase. The maximum height of 32 can truncate tall towers, particularly at *p* = 0.75.

Outside the timed phases, `skip_list_stats` traverses the active levels and counts data nodes on each level. The sum of these counts equals the number of forward pointer slots across all data nodes. Dividing by the level-0 count gives the mean node height.

### Search and insertion

All three operations share one traversal, `lower_bound`. Starting at the head on the highest active level, it moves right while the next key is strictly smaller than the target, then drops one level at the same node. At the bottom, its successor is the first key greater than or equal to the target, or `NULL` if the target exceeds every key. The strict comparison leaves an equal key available for the final membership check.

Insertion also records where the traversal stopped on each level in `predecessors`. Suppose level 0 contains `10 → 20 → 40`, and level 1 contains `10 → 40`. To insert 30 with height 2, the traversal records 10 on level 1 and 20 on level 0. The new node points to 40 on both levels. Setting the two predecessors’ links to 30 then places it in order on both chains.

If the key is already present, insertion returns `SKIP_LIST_EXISTS` before drawing a height or allocating memory. Otherwise it allocates the node and all its links in one block. On a newly opened level, the head serves as the predecessor. A successful insertion returns `SKIP_LIST_INSERTED`. Allocation failure returns `SKIP_LIST_NO_MEMORY` before any link or the active height changes.

### Deletion and memory ownership

Deletion uses the same predecessor array. If the bottom-level candidate is absent or has a different key, the function returns `false`. For a matching node, deletion walks upward from level 0. Wherever the predecessor points to the node, it redirects that link to the node’s successor. The first level that skips the node marks the end of its tower, so the loop can stop before reading beyond its pointer array. Deletion then frees the node once, drops any empty top levels, and returns `true`. Keeping one level active allows insertion immediately after the last deletion.

The list owns the head and every data node. To destroy the list, `skip_list_destroy` follows level 0 from the head, saving each successor before freeing the current node. This visits every allocation in the chain exactly once, even when several upper-level links refer to the same node. The function then frees the list object.

### Span variant

The baseline and Span implementations link against the same configuration code and expose the same API. The baseline counts along level 0. In the Span variant, a link records the number of level-0 steps to its destination. A null link stores the number of remaining keys after its source.

During insertion the search records each predecessor and its distance from the head. If a link of span *s* crosses the insertion point and its source is *d* bottom-level steps behind the bottom predecessor, inserting a node on this level splits the link into spans *d* + 1 and *s* − *d*. Higher links that cross the insertion point gain one step. Deletion merges the incoming and outgoing spans where the node occurs and subtracts one from every affected level.

Rank counts keys strictly below the target by summing spans along the search path. Selection skips links while their spans fit within the remaining zero-based index. An inclusive range count subtracts the number of keys below the lower bound from the number at or below the upper bound. These queries take expected logarithmic time under the usual random-height model with a sufficient height cap.

Both benchmarks accept `--order-stats`. For up to 1,000 shuffled query keys *x*, they time rank, selection at the resulting rank and the count in [*x*, `INT_MAX`]. Each time is the total CPU time for that phase in milliseconds.

### Verification

`make test` checks empty lists, duplicate insertion, missing keys, integer limits, deletion of a full-height node and reuse after the last deletion. It also tests custom callbacks and rejects invalid configurations and heights. A comparison against a boolean membership array replays 10,000 mixed operations for each of four configurations, including a single-level list.

`make sanitize` runs the same suite with AddressSanitizer and UndefinedBehaviorSanitizer. Both test targets passed. A separate macOS `leaks` run reported zero leaked bytes.
