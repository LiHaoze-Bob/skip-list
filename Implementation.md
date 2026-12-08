## Implementation

### Node layout and random height

The C11 implementation stores a set of distinct `int` keys. Each node holds one key and a flexible array of forward pointers. A node of height *h* has pointers at levels 0 through *h* − 1. Level 0 links every key in strictly increasing order. Each higher level links the subset of nodes tall enough to reach it.

The head has room for all 32 levels. Searches compare only the keys of its successors, so both `INT_MIN` and `INT_MAX` are valid keys. An empty list starts with one active level and a null forward pointer.

Each list has its own xorshift32 generator. For each new key, the generator produces one 32-bit word. The node starts at height 1 and gains one level for each trailing zero bit, up to height 32. For example, a word ending in binary `100` gives height 3. This implements the usual promotion rule with probability approximately one half per level. Passing a seed to `skip_list_create` makes the tower layout reproducible for the same sequence of operations. A zero seed uses the initial state 1 because xorshift32 would otherwise stay at zero.

### Search and insertion

All three operations share one traversal, `lower_bound`. Starting at the head on the highest active level, it moves right while the next key is strictly smaller than the target, then drops one level at the same node. At the bottom, its successor is the first key greater than or equal to the target, or `NULL` if the target exceeds every key. The strict comparison leaves an equal key available for the final membership check.

Insertion also records where the traversal stopped on each level in `predecessors`. Suppose level 0 contains `10 → 20 → 40`, and level 1 contains `10 → 40`. To insert 30 with height 2, the traversal records 10 on level 1 and 20 on level 0. The new node points to 40 on both levels. Setting the two predecessors’ links to 30 then places it in order on both chains.

If the key is already present, insertion returns `SKIP_LIST_EXISTS` before drawing a height or allocating memory. Otherwise it allocates the node and all its links in one block. On a newly opened level, the head serves as the predecessor. A successful insertion returns `SKIP_LIST_INSERTED`. Allocation failure returns `SKIP_LIST_NO_MEMORY` before any link or the active height changes.

### Deletion and memory ownership

Deletion uses the same predecessor array. If the bottom-level candidate is absent or has a different key, the function returns `false`. For a matching node, deletion walks upward from level 0. Wherever the predecessor points to the node, it redirects that link to the node’s successor. The first level that skips the node marks the end of its tower, so the loop can stop before reading beyond its pointer array. Deletion then frees the node once, drops any empty top levels, and returns `true`. Keeping one level active allows insertion immediately after the last deletion.

The list owns the head and every data node. To destroy the list, `skip_list_destroy` follows level 0 from the head, saving each successor before freeing the current node. This visits every allocation in the chain exactly once, even when several upper-level links refer to the same node. The function then frees the list object.

### Verification

`make test` runs the boundary cases and a reference-set comparison. The boundary cases exercise an empty list, repeated insertion followed by a single deletion, deletion of a missing key between existing keys, both integer limits, and reuse after the last deletion. A fixed seed gives the first node a full-height tower so that deleting it exercises the highest level. The comparison replays 10,000 mixed insertions, searches, and deletions under each of two seeds and checks the results against a boolean membership array.

`make sanitize` runs the same suite with AddressSanitizer and UndefinedBehaviorSanitizer. Both test targets passed. A separate macOS `leaks` run reported zero leaked bytes.
