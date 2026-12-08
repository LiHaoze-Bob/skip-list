#include "skip_list.h"

#include <assert.h>
#include <limits.h>
#include <stddef.h>
#include <stdio.h>

#ifdef NDEBUG
#error "These tests require enabled assertions"
#endif

static void test_empty_and_singleton(void)
{
    SkipList *list = skip_list_create(0);
    assert(list != NULL);
    assert(!skip_list_contains(list, 7));
    assert(!skip_list_delete(list, 7));

    assert(skip_list_insert(list, 7) == SKIP_LIST_INSERTED);
    assert(skip_list_insert(list, 7) == SKIP_LIST_EXISTS);
    assert(skip_list_contains(list, 7));
    assert(skip_list_delete(list, 7));
    assert(!skip_list_contains(list, 7));
    assert(!skip_list_delete(list, 7));
    assert(skip_list_insert(list, 7) == SKIP_LIST_INSERTED);

    skip_list_destroy(list);
    skip_list_destroy(NULL);
}

static void test_boundaries(void)
{
    const int keys[] = {0, INT_MAX, -8, INT_MIN, 13};
    SkipList *list = skip_list_create(UINT32_C(0x88004000));
    assert(list != NULL);
    for (size_t i = 0; i < sizeof(keys) / sizeof(keys[0]); ++i) {
        assert(skip_list_insert(list, keys[i]) == SKIP_LIST_INSERTED);
    }
    assert(!skip_list_delete(list, -7));
    assert(skip_list_delete(list, 0));
    assert(skip_list_delete(list, INT_MIN));
    assert(skip_list_delete(list, INT_MAX));
    assert(!skip_list_contains(list, INT_MIN));
    assert(!skip_list_contains(list, INT_MAX));
    assert(skip_list_contains(list, -8));
    assert(!skip_list_contains(list, 0));
    assert(skip_list_contains(list, 13));
    skip_list_destroy(list);
}

static void test_mixed_operations(uint32_t seed)
{
    enum { KEY_COUNT = 257 };
    bool present[KEY_COUNT] = {false};
    uint32_t state = 12345;
    SkipList *list = skip_list_create(seed);
    assert(list != NULL);
    for (int step = 0; step < 10000; ++step) {
        state = state * UINT32_C(1664525) + UINT32_C(1013904223);
        int key = (int)((state >> 8) % KEY_COUNT);
        switch (state % 3) {
        case 0:
            assert(skip_list_insert(list, key) ==
                   (present[key] ? SKIP_LIST_EXISTS : SKIP_LIST_INSERTED));
            present[key] = true;
            break;
        case 1:
            assert(skip_list_delete(list, key) == present[key]);
            present[key] = false;
            break;
        default:
            assert(skip_list_contains(list, key) == present[key]);
        }
    }
    for (int key = 0; key < KEY_COUNT; ++key) {
        assert(skip_list_contains(list, key) == present[key]);
        assert(skip_list_delete(list, key) == present[key]);
    }
    assert(skip_list_insert(list, -1) == SKIP_LIST_INSERTED);
    assert(skip_list_delete(list, -1));
    skip_list_destroy(list);
}

int main(void)
{
    test_empty_and_singleton();
    test_boundaries();
    test_mixed_operations(1);
    test_mixed_operations(2026);
    puts("All skip list tests passed.");
    return 0;
}
