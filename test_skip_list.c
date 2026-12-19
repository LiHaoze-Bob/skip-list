#include "skip_list.h"

#include <assert.h>
#include <limits.h>
#include <math.h>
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

static void test_order_statistics(void)
{
    SkipList *list = skip_list_create(UINT32_C(0x88004000));
    assert(list != NULL);
    int key;
    assert(!skip_list_select(list, 0, &key));
    assert(skip_list_rank(list, INT_MAX) == 0);
    assert(skip_list_range_count(list, INT_MIN, INT_MAX) == 0);

    const int keys[] = {0, INT_MAX, -8, INT_MIN, 13};
    for (size_t i = 0; i < sizeof(keys) / sizeof(keys[0]); ++i) {
        assert(skip_list_insert(list, keys[i]) == SKIP_LIST_INSERTED);
    }
    assert(skip_list_rank(list, INT_MIN) == 0);
    assert(skip_list_rank(list, -7) == 2);
    assert(skip_list_rank(list, INT_MAX) == 4);
    assert(skip_list_select(list, 0, &key) && key == INT_MIN);
    assert(skip_list_select(list, 4, &key) && key == INT_MAX);
    assert(!skip_list_select(list, 5, &key));
    assert(!skip_list_select(list, SIZE_MAX, &key));
    assert(!skip_list_select(list, 0, NULL));
    assert(skip_list_range_count(list, INT_MIN, INT_MAX) == 5);
    assert(skip_list_range_count(list, 13, 13) == 1);
    assert(skip_list_range_count(list, 1, 12) == 0);
    assert(skip_list_range_count(list, 13, -8) == 0);
    assert(skip_list_delete(list, 0));
    assert(skip_list_range_count(list, -8, 13) == 2);
    assert(skip_list_select(list, 2, &key) && key == 13);
    skip_list_destroy(list);
}

static void check_order(const SkipList *list, const bool *present, int count)
{
    size_t rank = 0;
    int selected;
    for (int key = 0; key < count; ++key) {
        assert(skip_list_rank(list, key) == rank);
        if (present[key]) {
            assert(skip_list_select(list, rank, &selected) && selected == key);
            ++rank;
        }
        assert(skip_list_range_count(list, 0, key) == rank);
    }
    assert(!skip_list_select(list, rank, &selected));
}

static void test_mixed_operations(SkipListConfig config)
{
    enum { KEY_COUNT = 257 };
    bool present[KEY_COUNT] = {false};
    uint32_t state = 12345;
    SkipList *list = skip_list_create_with_config(&config);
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
        if (step % 250 == 0) {
            check_order(list, present, KEY_COUNT);
        }
    }
    check_order(list, present, KEY_COUNT);
    for (int key = 0; key < KEY_COUNT; ++key) {
        assert(skip_list_contains(list, key) == present[key]);
        assert(skip_list_delete(list, key) == present[key]);
    }
    assert(skip_list_insert(list, -1) == SKIP_LIST_INSERTED);
    assert(skip_list_delete(list, -1));
    skip_list_destroy(list);
}

static void test_default_layout(void)
{
    SkipList *list = skip_list_create(UINT32_C(0x88004000));
    assert(list != NULL);
    assert(skip_list_insert(list, 9) == SKIP_LIST_INSERTED);
    SkipListStats stats = skip_list_stats(list);
    assert(stats.height == 32);
    assert(stats.level_sizes[31] == 1);
    assert(skip_list_delete(list, 9));
    stats = skip_list_stats(list);
    assert(stats.height == 1 && stats.level_sizes[0] == 0);
    skip_list_destroy(list);
}

static uint32_t next_integer(uint32_t *state)
{
    return (*state)++;
}

static int height_from_key(int key, const SkipListConfig *config, uint32_t *state)
{
    (void)config;
    (void)state;
    return key;
}

static void test_invalid_height(void)
{
    SkipListConfig config = skip_list_default_config(1);
    config.max_height = 2;
    config.height = height_from_key;
    SkipList *list = skip_list_create_with_config(&config);
    assert(list != NULL);
    assert(skip_list_insert(list, 0) == SKIP_LIST_INVALID_HEIGHT);
    assert(skip_list_insert(list, 3) == SKIP_LIST_INVALID_HEIGHT);
    assert(skip_list_stats(list).level_sizes[0] == 0);
    assert(skip_list_insert(list, 2) == SKIP_LIST_INSERTED);
    assert(skip_list_stats(list).height == 2);
    skip_list_destroy(list);
}

static void test_policies(void)
{
    SkipListConfig config = skip_list_default_config(4);
    config.max_height = 3;
    config.random = next_integer;
    SkipList *list = skip_list_create_with_config(&config);
    assert(list != NULL);
    config.height = height_from_key;
    SkipList *other = skip_list_create_with_config(&config);
    assert(other != NULL);
    for (int key = 1; key <= 3; ++key) {
        assert(skip_list_insert(list, key) == SKIP_LIST_INSERTED);
        assert(skip_list_insert(list, key) == SKIP_LIST_EXISTS);
        assert(skip_list_insert(other, key) == SKIP_LIST_INSERTED);
    }
    SkipListStats stats = skip_list_stats(list);
    assert(stats.height == 3 && stats.level_sizes[0] == 3);
    assert(stats.level_sizes[1] == 2 && stats.level_sizes[2] == 1);
    assert(skip_list_delete(list, 1));
    assert(skip_list_stats(list).height == 2);
    stats = skip_list_stats(other);
    assert(stats.level_sizes[1] == 2 && stats.level_sizes[2] == 1);
    assert(skip_list_delete(other, 1));
    assert(skip_list_stats(other).height == 3);
    skip_list_destroy(other);
    skip_list_destroy(list);
}

static void test_probability(void)
{
    SkipListConfig config = skip_list_default_config(UINT32_C(0x40000001));
    config.random = next_integer;
    config.max_height = 4;
    config.p = 0.25;
    SkipList *list = skip_list_create_with_config(&config);
    assert(list != NULL);
    assert(skip_list_insert(list, 1) == SKIP_LIST_INSERTED);
    assert(skip_list_stats(list).height == 1);
    skip_list_destroy(list);

    config.p = 0.5;
    config.height = skip_list_geometric_height;
    list = skip_list_create_with_config(&config);
    assert(list != NULL);
    assert(skip_list_insert(list, 1) == SKIP_LIST_INSERTED);
    assert(skip_list_stats(list).height == 4);
    skip_list_destroy(list);
}

static double predict_hot(int key, const void *context)
{
    if (key == *(const int *)context) {
        return 0.5;
    }
    return key < 0 ? NAN : 0;
}

static void test_learned(void)
{
    int hot = 7;
    SkipListConfig config = skip_list_default_config(42);
    config.height = skip_list_learned_height;
    assert(!skip_list_create_with_config(&config));
    config.prediction = (SkipListPrediction){16, predict_hot, &hot};
    config.p = 0;
    SkipList *list = skip_list_create_with_config(&config);
    assert(list);
    assert(skip_list_insert(list, -1) == SKIP_LIST_INSERTED);
    assert(skip_list_insert(list, 4) == SKIP_LIST_INSERTED);
    assert(skip_list_insert(list, hot) == SKIP_LIST_INSERTED);
    assert(skip_list_insert(list, hot) == SKIP_LIST_EXISTS);
    SkipListStats stats = skip_list_stats(list);
    assert(stats.height == 5 && stats.level_sizes[1] == 1);
    assert(skip_list_contains(list, hot) && skip_list_rank(list, hot) == 2);
    assert(skip_list_delete(list, hot) && skip_list_stats(list).height == 1);
    assert(skip_list_insert(list, hot) == SKIP_LIST_INSERTED);
    skip_list_destroy(list);
    config.max_height = 3;
    config.p = 0.5;
    test_mixed_operations(config);
}

static void test_invalid_config(void)
{
    SkipListConfig config = skip_list_default_config(1);
    assert(skip_list_create_with_config(NULL) == NULL);
    config.max_height = 0;
    assert(skip_list_create_with_config(&config) == NULL);
    config.max_height = SKIP_LIST_MAX_HEIGHT + 1;
    assert(skip_list_create_with_config(&config) == NULL);
    config.max_height = 1;
    config.p = NAN;
    assert(skip_list_create_with_config(&config) == NULL);
    config.p = 1.1;
    assert(skip_list_create_with_config(&config) == NULL);
    config.p = 0.5;
    config.random = NULL;
    assert(skip_list_create_with_config(&config) == NULL);
    config = skip_list_default_config(1);
    config.height = NULL;
    assert(skip_list_create_with_config(&config) == NULL);
}

int main(void)
{
    test_empty_and_singleton();
    test_boundaries();
    test_order_statistics();
    test_default_layout();
    test_policies();
    test_probability();
    test_invalid_config();
    test_invalid_height();
    test_learned();
    test_mixed_operations(skip_list_default_config(1));
    SkipListConfig config = skip_list_default_config(2026);
    test_mixed_operations(config);
    config.p = 0.25;
    test_mixed_operations(config);
    config.max_height = 1;
    test_mixed_operations(config);
    puts("All skip list tests passed.");
    return 0;
}
