#include "bptree.h"

#include <assert.h>
#include <limits.h>
#include <stdio.h>

#ifdef NDEBUG
#error "These tests require enabled assertions"
#endif

static void test_boundaries(BPTBackend backend)
{
    BPTree *tree = bpt_create(3, backend, 0);
    assert(tree && bpt_validate(tree));
    assert(!bpt_contains(tree, 0));
    assert(!bpt_delete(tree, INT_MIN));
    const int keys[] = {0, INT_MAX, -1, INT_MIN, 1, 5, -5, 3, 7, 4};
    size_t n = sizeof(keys) / sizeof(keys[0]);
    for (size_t i = 0; i < n; ++i) {
        assert(bpt_insert(tree, keys[i]) == BPT_INSERTED);
        assert(bpt_insert(tree, keys[i]) == BPT_EXISTS);
        assert(bpt_stats(tree).size == i + 1);
        assert(bpt_validate(tree));
    }
    assert(!bpt_contains(tree, 2));
    for (size_t i = 0; i < n; ++i) {
        assert(bpt_contains(tree, keys[i]));
        assert(bpt_delete(tree, keys[i]));
        assert(!bpt_delete(tree, keys[i]));
        assert(!bpt_contains(tree, keys[i]));
        assert(bpt_validate(tree));
    }
    assert(bpt_stats(tree).size == 0 && bpt_stats(tree).height == 1);
    assert(bpt_insert(tree, INT_MIN) == BPT_INSERTED);
    assert(bpt_contains(tree, INT_MIN));
    bpt_destroy(tree);
}

static void test_cascades(BPTBackend backend, size_t order, int direction)
{
    BPTree *tree = bpt_create(order, backend, 42);
    assert(tree);
    for (int i = 0; i < 1024; ++i) {
        assert(bpt_insert(tree, direction * i) == BPT_INSERTED);
        assert(bpt_validate(tree));
    }
    assert(bpt_stats(tree).height >= 3);
    for (int i = 0; i < 1024; ++i) {
        assert(bpt_delete(tree, direction * i));
        assert(bpt_validate(tree));
    }
    BPTStats stats = bpt_stats(tree);
    assert(stats.height == 1 && stats.size == 0);
    assert(stats.splits > 0 && stats.splits == stats.merges);
    bpt_destroy(tree);
}

static void test_mixed(BPTBackend backend, size_t order)
{
    enum { RANGE = 503 };
    bool present[RANGE] = {false};
    size_t size = 0;
    uint32_t state = 1234;
    BPTree *tree = bpt_create(order, backend, 987);
    assert(tree);
    for (int i = 0; i < 12000; ++i) {
        state = state * UINT32_C(1664525) + UINT32_C(1013904223);
        int k = (int)((state >> 8) % RANGE);
        int key = k - RANGE / 2;
        if (state % 3 == 0) {
            assert(bpt_insert(tree, key) == (present[k] ? BPT_EXISTS : BPT_INSERTED));
            size += !present[k];
            present[k] = true;
        } else if (state % 3 == 1) {
            assert(bpt_delete(tree, key) == present[k]);
            size -= present[k];
            present[k] = false;
        }
        assert(bpt_contains(tree, key) == present[k]);
        assert(bpt_stats(tree).size == size);
        assert(bpt_validate(tree));
        if (i % 100 == 0) {
            for (int j = 0; j < RANGE; ++j) {
                assert(bpt_contains(tree, j - RANGE / 2) == present[j]);
            }
        }
    }
    if (order <= 8) {
        assert(bpt_stats(tree).borrows > 0);
    }
    bpt_destroy(tree);
}

int main(void)
{
    assert(!bpt_create(2, BPT_SKIP_LIST, 42));
    assert(!bpt_create(SIZE_MAX, BPT_ARRAY_LINEAR, 42));
    assert(!bpt_create(4, (BPTBackend)99, 42));
    bpt_destroy(NULL);
    for (int b = BPT_SKIP_LIST; b <= BPT_ARRAY_BINARY; ++b) {
        test_boundaries(b);
        for (size_t order = 3; order <= 8; ++order) {
            test_cascades(b, order, 1);
            test_cascades(b, order, -1);
            test_mixed(b, order);
        }
        test_mixed(b, 1024);
    }
    puts("B+ tree tests passed");
    return 0;
}
