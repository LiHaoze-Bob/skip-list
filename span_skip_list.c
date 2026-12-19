#include "skip_list.h"

#include <stdlib.h>

typedef struct Node Node;

typedef struct {
    Node *next;
    size_t span;
} Link;

struct Node {
    int key;
    Link levels[];
};

struct SkipList {
    Node *head;
    int height;
    size_t size;
    SkipListConfig config;
    uint32_t random_state;
};

typedef struct {
    Link *link;
    size_t rank;
} PathEntry;

static Node *allocate_node(int key, int height)
{
    Node *node = malloc(sizeof(*node) + (size_t)height * sizeof(Link));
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
        list->head->levels[level] = (Link){NULL, 0};
    }
    list->height = 1;
    list->size = 0;
    list->config = *config;
    list->random_state = config->seed;
    return list;
}

void skip_list_destroy(SkipList *list)
{
    if (list == NULL) {
        return;
    }
    Node *node = list->head;
    while (node != NULL) {
        Node *next = node->levels[0].next;
        free(node);
        node = next;
    }
    free(list);
}

SkipListStats skip_list_stats(const SkipList *list)
{
    SkipListStats stats = {.height = list->height};
    for (int level = 0; level < list->height; ++level) {
        const Node *node = list->head->levels[level].next;
        while (node != NULL) {
            ++stats.level_sizes[level];
            node = node->levels[level].next;
        }
    }
    return stats;
}

static Node *lower_bound(const SkipList *list, int key, PathEntry *path, size_t *rank)
{
    Node *node = list->head;
    size_t passed = 0;
    for (int level = list->height - 1; level >= 0; --level) {
        Link *link = &node->levels[level];
        while (link->next != NULL && link->next->key < key) {
            passed += link->span;
            node = link->next;
            link = &node->levels[level];
        }
        if (!path && !rank && link->next && link->next->key == key) {
            return link->next;
        }
        if (path != NULL) {
            path[level] = (PathEntry){link, passed};
        }
    }
    if (rank != NULL) {
        *rank = passed;
    }
    return node->levels[0].next;
}

bool skip_list_contains(const SkipList *list, int key)
{
    const Node *node = lower_bound(list, key, NULL, NULL);
    return node != NULL && node->key == key;
}

size_t skip_list_rank(const SkipList *list, int key)
{
    size_t rank;
    lower_bound(list, key, NULL, &rank);
    return rank;
}

bool skip_list_select(const SkipList *list, size_t index, int *key)
{
    if (index >= list->size || key == NULL) {
        return false;
    }
    const Node *node = list->head;
    for (int level = list->height - 1; level >= 0; --level) {
        const Link *link = &node->levels[level];
        while (link->next != NULL && link->span <= index) {
            index -= link->span;
            node = link->next;
            link = &node->levels[level];
        }
    }
    *key = node->levels[0].next->key;
    return true;
}

size_t skip_list_range_count(const SkipList *list, int low, int high)
{
    if (low > high) {
        return 0;
    }
    size_t end;
    const Node *node = lower_bound(list, high, NULL, &end);
    if (node != NULL && node->key == high) {
        ++end;
    }
    return end - skip_list_rank(list, low);
}

SkipListInsertResult skip_list_insert(SkipList *list, int key)
{
    PathEntry path[SKIP_LIST_MAX_HEIGHT];
    Node *candidate = lower_bound(list, key, path, NULL);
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
        Link *head = &list->head->levels[level];
        *head = (Link){NULL, list->size};
        path[level] = (PathEntry){head, 0};
    }
    for (int level = 0; level < height; ++level) {
        Link *link = path[level].link;
        size_t gap = path[0].rank - path[level].rank;
        node->levels[level] = (Link){link->next, link->span - gap};
        *link = (Link){node, gap + 1};
    }
    for (int level = height; level < list->height; ++level) {
        ++path[level].link->span;
    }
    if (height > list->height) {
        list->height = height;
    }
    ++list->size;
    return SKIP_LIST_INSERTED;
}

bool skip_list_delete(SkipList *list, int key)
{
    PathEntry path[SKIP_LIST_MAX_HEIGHT];
    Node *node = lower_bound(list, key, path, NULL);
    if (node == NULL || node->key != key) {
        return false;
    }
    for (int level = 0; level < list->height; ++level) {
        Link *link = path[level].link;
        if (link->next == node) {
            link->next = node->levels[level].next;
            link->span += node->levels[level].span;
        }
        --link->span;
    }
    free(node);
    --list->size;
    while (list->height > 1 && list->head->levels[list->height - 1].next == NULL) {
        --list->height;
    }
    return true;
}
