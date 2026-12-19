#ifndef BPTREE_H
#define BPTREE_H

#include "skip_list.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef struct BPTree BPTree;
typedef enum {
    BPT_SKIP_LIST,
    BPT_LINKED_LIST,
    BPT_ARRAY_LINEAR,
    BPT_ARRAY_BINARY
} BPTBackend;

typedef enum { BPT_INSERTED, BPT_EXISTS, BPT_NO_MEMORY } BPTInsertResult;

typedef struct {
    size_t size, height;             /* Keys and levels, including the root. */
    size_t splits, borrows, merges;   /* Cumulative since creation. */
} BPTStats;

/* Order is both the maximum fanout and the leaf capacity (3..INT_MAX). */
BPTree *bpt_create(size_t order, BPTBackend backend, uint32_t seed);
BPTree *bpt_create_learned(size_t order, uint32_t seed, SkipListPrediction prediction);
void bpt_destroy(BPTree *tree);
bool bpt_contains(const BPTree *tree, int key);
BPTInsertResult bpt_insert(BPTree *tree, int key);
bool bpt_delete(BPTree *tree, int key);
BPTStats bpt_stats(const BPTree *tree);
bool bpt_validate(const BPTree *tree);

#endif
