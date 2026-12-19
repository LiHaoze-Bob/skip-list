
# Theoretical Analysis of Skip Lists

## 1. Structure and Random Promotion

A skip list is a probabilistic data structure based on
multiple levels of sorted linked lists. The bottom level
contains all elements, while the higher levels contain
subsets of the elements in the lower levels.

When a new node is inserted, it starts at level 0 and is
promoted to the next level with probability $p$. This
process continues until a promotion fails or the maximum
height is reached.

Let $L_i$ be the number of nodes at level $i$. Since the
probability of reaching level $i$ is $p^i$, we have

$$
E[L_i] = np^i
$$

Therefore, the expected number of nodes decreases as the level increases. 

In our implementation, both the promotion probability
and the maximum height can be configured.

## 2. Find Operation

The search starts from the head node at the highest
active level.
### Pseudocode

```
Find(target):
    current = head
    level = height - 1

    while (level >= 0)
        while (current.next[level] ≠ NULL
              and current.next[level].key < target)
            current = current.next[level]

        level = level - 1

    candidate = current.next[0]

    if candidate ≠ NULL and candidate.key = target:
        return True
    else
        return False
```

Our implementation uses the `lower_bound()` function
to perform this traversal. It returns the first node
whose key is greater than or equal to the target,
if such a node exists.62232

## 3. Insertion Operation

Insertion uses a top-down search to find the correct
position of the new key.

During the search, the predecessor at each level is
stored in the `predecessors` array.

After detecting whether the key already exists, the
height of the new node is randomly generated. The
forward pointers are then updated at each level
occupied by the new node.

This approach avoids searching for the predecessor
again at every level.

For each occupied level, only two pointer assignments
are required:

```c
node->next[level] = predecessors[level]->next[level];
predecessors[level]->next[level] = node;
```

## 4. Deletion Operation

Deletion begins with the same top-down search used
by insertion.

After locating the target node, its predecessors
are used to bypass it at every occupied level.
The memory occupied by the deleted node is then
released.

If the highest active levels become empty, the
active height of the skip list is reduced.

## 5. Time Complexity Analysis

### 5.1 Expected Height

The expected number of nodes at level $i$ is

$$
E[L_i] = np^i
$$

The level at which the expected number of nodes
becomes approximately one satisfies

$$
np^i \approx 1
$$

Solving for $i$ gives

$$
i \approx \log_{1/p} n
$$

Under the standard random promotion model, the
expected height is therefore $O(\log n)$ for a fixed
promotion probability $0 < p < 1$.

### 5.2 Expected Search Complexity

Consider the search path in reverse.

At a given level, each node has probability $p$
of also appearing at the next higher level.

The expected number of horizontal steps before
encountering such a node is bounded by a geometric
distribution:

$$
E[X] \leq \frac{1}{p}
$$

Thus, for a fixed promotion probability, the
expected number of steps per level is constant.

Since the expected number of levels is logarithmic,

$$
E[T_{\mathrm{find}}]
= O\left(\frac{1}{p}\log_{1/p} n\right)
= O(\log n)
$$

This analysis assumes that the maximum allowed
height is sufficiently large for the input size.

### 5.3 Insertion and Deletion Complexity

Both insertion and deletion first perform a
top-down search. Their expected search cost is

$$
O(\log n)
$$

The subsequent pointer updates require constant
time per affected level.

Therefore, under the same assumptions,

$$
E[T_{\mathrm{insert}}] = O(\log n)
$$

$$
E[T_{\mathrm{delete}}] = O(\log n)
$$

### 5.4 Worst-Case Complexity

Random promotion does not guarantee a balanced
structure. An unfavorable distribution of node
heights may require a linear search.

For a fixed maximum height, the worst-case time
complexities of find, insertion and deletion
are all $O(n)$.

## 6. Space Complexity Analysis

A node reaching height $h$ requires $h$ forward
pointers.

Let $H$ denote the configured maximum height.
The expected total number of forward pointers in
all data nodes is

$$
E[S] = \sum_{i=0}^{H-1} np^i
$$

Using the geometric series,

$$
E[S]
= n\frac{1-p^H}{1-p}
\leq \frac{n}{1-p}
$$

For a fixed promotion probability $0 < p < 1$,

$$
E[S] = O(n)
$$

In our implementation, a flexible array member
is used to allocate only the necessary number
of forward pointers for each node.

Therefore, nodes with smaller heights do not
waste memory on unused pointer slots.

Including the head node, the expected space
complexity is $O(n+H)$, and the worst-case space
complexity is $O((n+1)H)$.

## 7. Complexity Summary

| Operation | Expected Time | Worst-Case Time |
| --------- | ------------- | --------------- |
| Find      | $O(\log n)$ | $O(n)$        |
| Insert    | $O(\log n)$ | $O(n)$        |
| Delete    | $O(\log n)$ | $O(n)$        |

The expected time bounds assume a fixed promotion
probability strictly between 0 and 1 and a sufficiently
large height limit. The worst-case bounds assume
a fixed maximum height or a height limit of $O(\log n)$.
## 8. Indexable Skip Lists

A standard skip list can efficiently find a given key.
However, finding the kth smallest key may require
counting nodes one by one at level 0.

An indexable skip list stores a span with each forward
pointer. The span is the number of positions advanced
at level 0 when following the pointer.

For example, suppose level 0 contains the keys
10, 20, 30, 40 and 50. If a forward pointer goes
from 10 to 40, its span is 3.

### 8.1 Rank and Select

The rank of a key is its position in sorted order,
starting from 1. The head node has rank 0.

To find the rank of an existing key, we follow the
same search path as in Section 2 and add the span
of each forward step. Since the search stops at the
predecessor, we add 1 to obtain the rank of the key.

To find the kth smallest key, we move forward only
if the current rank plus the next span does not
exceed $k$. Otherwise, we move down one level.

In the example above, the rank of 10 is 1. Following
the pointer from 10 to 40 gives a rank of $1+3=4$.
Therefore, 40 is the fourth smallest key.

### 8.2 Time Complexity

Insertion and deletion also update the spans of
pointers that cross the modified position. This
requires constant time per affected level.

Under the assumptions in Section 7, both rank and
select take $O(\log n)$ expected time. The expected
time complexities of find, insertion and deletion
remain $O(\log n)$.

## 9. Learning-Augmented Skip Lists

In a standard skip list, all keys have the same
promotion probability. However, some keys may be
searched for much more often than others.

Fu et al. proposed a skip list that uses the predicted
search frequency of each key to determine whether
it should be promoted.

### 9.1 Promotion Based on Search Frequency

Let $q_i$ be the predicted fraction of searches for
key $i$. For promotion to level $\ell$, the threshold is

$$
\frac{2^\ell-1}{n}
$$

If $q_i$ reaches or exceeds this threshold, the node
is promoted automatically. Otherwise, it is promoted
with probability $1/2$.

For example, when $n=100$, the threshold for level 2
is $3/100$. A key expected to receive 5% of all searches
is guaranteed to reach level 2.

### 9.2 Search Complexity

The search can stop as soon as the target key is
found at any level. Frequently searched keys can
therefore be found without going down to level 0.

When the predictions are accurate and a few keys
account for most searches, this can reduce the
average search time. Even when the predictions are
inaccurate, the expected search time remains
$O(\log n)$ under this promotion rule.

Reference: Fu et al., [Learning-Augmented Search Data Structures](https://arxiv.org/abs/2402.10457v2), Section 2.