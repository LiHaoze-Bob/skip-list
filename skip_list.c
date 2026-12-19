#include "skip_list.h"

#include <stdlib.h>

typedef struct Node {
    int key;
    struct Node *next[];
} Node;

struct SkipList {
    Node *head;
    int height;
    SkipListConfig config;
    uint32_t random_state;
};

static Node *allocate_node(int key, int height)
{
    Node *node = malloc(sizeof(*node) + (size_t)height * sizeof(node->next[0]));
    if (node != NULL) {
        node->key = key;
    }
    return node;
}

SkipList *skip_list_create_with_config(const SkipListConfig *config)
{
    if (!skip_list_config_valid(config)) {
        return NULL;
    }
    SkipList *list = malloc(sizeof(*list));
    if (list == NULL) {
        return NULL;
    }
    list->head = allocate_node(0, config->max_height);
    if (list->head == NULL) {
        free(list);
        return NULL;
    }
    for (int level = 0; level < config->max_height; ++level) {
        list->head->next[level] = NULL;
    }
    list->height = 1;
    list->config = *config;
    list->random_state = config->seed;
    return list;
}

SkipListStats skip_list_stats(const SkipList *list)
{
    SkipListStats stats = {.height = list->height};
    for (int level = 0; level < list->height; ++level) {
        const Node *node = list->head->next[level];
        while (node != NULL) {
            ++stats.level_sizes[level];
            node = node->next[level];
        }
    }
    return stats;
}

static Node *lower_bound(const SkipList *list, int target, Node **predecessors)
{
    Node *current = list->head;
    for (int level = list->height - 1; level >= 0; --level) {
        Node *next = current->next[level];
        while (next != NULL && next->key < target) {
            current = next;
            next = current->next[level];
        }
        if (predecessors == NULL && next != NULL && next->key == target) {
            return next;
        }
        if (predecessors != NULL) {
            predecessors[level] = current;
        }
    }
    return current->next[0];
}

bool skip_list_contains(const SkipList *list, int key)
{
    const Node *candidate = lower_bound(list, key, NULL);
    return candidate != NULL && candidate->key == key;
}

size_t skip_list_rank(const SkipList *list, int key)
{
    size_t rank = 0;
    const Node *node = list->head->next[0];
    while (node != NULL && node->key < key) {
        ++rank;
        node = node->next[0];
    }
    return rank;
}

bool skip_list_select(const SkipList *list, size_t index, int *key)
{
    const Node *node = list->head->next[0];
    while (node != NULL && index > 0) {
        node = node->next[0];
        --index;
    }
    if (node == NULL || key == NULL) {
        return false;
    }
    *key = node->key;
    return true;
}

size_t skip_list_range_count(const SkipList *list, int low, int high)
{
    size_t count = 0;
    const Node *node = lower_bound(list, low, NULL);
    while (node != NULL && node->key <= high) {
        ++count;
        node = node->next[0];
    }
    return count;
}

SkipListInsertResult skip_list_insert(SkipList *list, int key)
{
    Node *predecessors[SKIP_LIST_MAX_HEIGHT];
    Node *candidate = lower_bound(list, key, predecessors);
    if (candidate != NULL && candidate->key == key) {
        return SKIP_LIST_EXISTS;
    }

    uint32_t state = list->random_state;
    int height = list->config.height(key, &list->config, &state);
    if (height < 1 || height > list->config.max_height) {
        return SKIP_LIST_INVALID_HEIGHT;
    }
    Node *node = allocate_node(key, height);
    if (node == NULL) {
        return SKIP_LIST_NO_MEMORY;
    }
    list->random_state = state;
    for (int level = list->height; level < height; ++level) {
        predecessors[level] = list->head;
    }
    for (int level = 0; level < height; ++level) {
        node->next[level] = predecessors[level]->next[level];
        predecessors[level]->next[level] = node;
    }
    if (height > list->height) {
        list->height = height;
    }
    return SKIP_LIST_INSERTED;
}

bool skip_list_delete(SkipList *list, int key)
{
    Node *predecessors[SKIP_LIST_MAX_HEIGHT];
    Node *node = lower_bound(list, key, predecessors);
    if (node == NULL || node->key != key) {
        return false;
    }
    for (int level = 0; level < list->height; ++level) {
        if (predecessors[level]->next[level] != node) {
            break;
        }
        predecessors[level]->next[level] = node->next[level];
    }
    free(node);
    while (list->height > 1 && list->head->next[list->height - 1] == NULL) {
        --list->height;
    }
    return true;
}

void skip_list_destroy(SkipList *list)
{
    if (list == NULL) {
        return;
    }
    Node *current = list->head;
    while (current != NULL) {
        Node *next = current->next[0];
        free(current);
        current = next;
    }
    free(list);
}
