#include "benchmark_history.h"

#include <stdlib.h>

static int compare(const void *a, const void *b)
{
    const KeyCount *left = a, *right = b;
    return (left->key > right->key) - (left->key < right->key);
}

static size_t sample(size_t n, uint32_t *state)
{
    *state = *state * UINT32_C(1664525) + UINT32_C(1013904223);
    size_t pool = *state < UINT32_MAX * 0.8 && n > 8 ? 8 : n;
    *state = *state * UINT32_C(1664525) + UINT32_C(1013904223);
    return ((uint64_t)*state * pool) >> 32;
}

bool prepare_queries(QueryHistory *history, int *keys, size_t n, uint32_t seed)
{
    KeyCount *entries = calloc(n, sizeof(*entries));
    if (!entries) {
        return false;
    }
    for (size_t i = 0; i < n; ++i) {
        entries[i].key = keys[i];
        ++entries[sample(n, &seed)].hits;
    }
    for (size_t i = 0; i < n; ++i) {
        keys[i] = entries[sample(n, &seed)].key;
    }
    qsort(entries, n, sizeof(*entries), compare);
    *history = (QueryHistory){n, entries};
    return true;
}

double historical_frequency(int key, const void *context)
{
    const QueryHistory *history = context;
    KeyCount target = {.key = key};
    const KeyCount *entry = bsearch(&target, history->entries, history->count,
                                    sizeof(*entry), compare);
    return entry ? (double)entry->hits / history->count : 0;
}
