#ifndef SKIP_LIST_H
#define SKIP_LIST_H

#include <stdbool.h>
#include <stdint.h>

typedef struct SkipList SkipList;

typedef enum {
    SKIP_LIST_INSERTED,
    SKIP_LIST_EXISTS,
    SKIP_LIST_NO_MEMORY
} SkipListInsertResult;


SkipList *skip_list_create(uint32_t seed);

bool skip_list_contains(const SkipList *list, int key);
SkipListInsertResult skip_list_insert(SkipList *list, int key);

bool skip_list_delete(SkipList *list, int key);

void skip_list_destroy(SkipList *list);

#endif
