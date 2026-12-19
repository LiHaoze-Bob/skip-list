#ifndef SKIP_LIST_H
#define SKIP_LIST_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef struct SkipList SkipList;
typedef struct SkipListConfig SkipListConfig;

enum { SKIP_LIST_MAX_HEIGHT = 32 };

typedef uint32_t (*SkipListRandom)(uint32_t *state);
typedef int (*SkipListHeight)(int key, const SkipListConfig *config, uint32_t *state);

typedef struct {
    size_t population;
    double (*frequency)(int key, const void *context);
    const void *context;
} SkipListPrediction;

struct SkipListConfig {
    uint32_t seed;
    int max_height;
    double p;
    SkipListRandom random;
    SkipListHeight height;
    SkipListPrediction prediction;
};

typedef struct {
    int height;
    size_t level_sizes[SKIP_LIST_MAX_HEIGHT];
} SkipListStats;

typedef enum {
    SKIP_LIST_INSERTED,
    SKIP_LIST_EXISTS,
    SKIP_LIST_NO_MEMORY,
    SKIP_LIST_INVALID_HEIGHT
} SkipListInsertResult;

SkipListConfig skip_list_default_config(uint32_t seed);
bool skip_list_config_valid(const SkipListConfig *config);
int skip_list_geometric_height(int key, const SkipListConfig *config, uint32_t *state);
int skip_list_learned_height(int key, const SkipListConfig *config, uint32_t *state);

SkipList *skip_list_create(uint32_t seed);
SkipList *skip_list_create_with_config(const SkipListConfig *config);
void skip_list_destroy(SkipList *list);

bool skip_list_contains(const SkipList *list, int key);
SkipListInsertResult skip_list_insert(SkipList *list, int key);
bool skip_list_delete(SkipList *list, int key);
SkipListStats skip_list_stats(const SkipList *list);
size_t skip_list_rank(const SkipList *list, int key);
bool skip_list_select(const SkipList *list, size_t index, int *key);
size_t skip_list_range_count(const SkipList *list, int low, int high);

#endif
