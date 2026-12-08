#include "skip_list.h"

#include <stdlib.h>

enum { MAX_HEIGHT = 32 };

typedef struct Node {
    int key;
    struct Node *next[];
} Node;

struct SkipList {
    Node *head;
    int height;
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

SkipList *skip_list_create(uint32_t seed)
{
    SkipList *list = malloc(sizeof(*list));
    if (list == NULL) {
        return NULL;
    }
    list->head = allocate_node(0, MAX_HEIGHT);
    if (list->head == NULL) {
        free(list);
        return NULL;
    }
    for (int level = 0; level < MAX_HEIGHT; ++level) {
        list->head->next[level] = NULL;
    }
    list->height = 1;
    list->random_state = seed == 0 ? 1 : seed;
    return list;
}

static int random_height(SkipList *list)
{
    uint32_t bits = list->random_state;
    bits ^= bits << 13;
    bits ^= bits >> 17;
    bits ^= bits << 5;
    list->random_state = bits;

    int height = 1;
    while (height < MAX_HEIGHT && (bits & 1u) == 0) {
        ++height;
        bits >>= 1;
    }
    return height;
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

SkipListInsertResult skip_list_insert(SkipList *list, int key)
{
    Node *predecessors[MAX_HEIGHT];
    Node *candidate = lower_bound(list, key, predecessors);
    if (candidate != NULL && candidate->key == key) {
        return SKIP_LIST_EXISTS;
    }

    int height = random_height(list);
    Node *node = allocate_node(key, height);
    if (node == NULL) {
        return SKIP_LIST_NO_MEMORY;
    }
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
    Node *predecessors[MAX_HEIGHT];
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
