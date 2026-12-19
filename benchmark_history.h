#ifndef BENCHMARK_HISTORY_H
#define BENCHMARK_HISTORY_H

#include "skip_list.h"

typedef struct {
    int key;
    size_t hits;
} KeyCount;

typedef struct {
    size_t count;
    KeyCount *entries;
} QueryHistory;

bool prepare_queries(QueryHistory *history, int *keys, size_t n, uint32_t seed);
double historical_frequency(int key, const void *context);

#endif
