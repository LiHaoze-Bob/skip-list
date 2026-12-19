#include "bptree.h"
#include "skip_list.h"

#include <limits.h>
#include <stdlib.h>
#include <string.h>

typedef struct Node Node;

/* In an internal node, key is the child's minimum. Caching the leftmost
   minimum too lets all children use the same representation. */
typedef struct {
    int key;
    Node *child;
} Entry;

typedef struct Tower {
    Entry entry;
    int height;
    struct Tower *next[];
} Tower;

struct Node {
    BPTBackend backend;
    bool leaf;
    size_t count;
    Node *next_leaf;
    union {
        Entry *array;
        Tower *head;
    };
};

struct BPTree {
    Node *root;
    size_t order;
    BPTBackend backend;
    SkipListConfig config;
    uint32_t state;
    BPTStats stats;
};

static bool uses_array(BPTBackend backend)
{
    return backend == BPT_ARRAY_BINARY || backend == BPT_ARRAY_LINEAR;
}

static Tower *new_tower(int height)
{
    Tower *tower = malloc(sizeof(*tower) + (size_t)height * sizeof(Tower *));
    if (tower) {
        tower->height = height;
        for (int i = 0; i < height; ++i) {
            tower->next[i] = NULL;
        }
    }
    return tower;
}

static Node *new_node(const BPTree *tree, bool leaf)
{
    Node *node = malloc(sizeof(*node));
    if (!node) {
        return NULL;
    }
    *node = (Node){.backend = tree->backend, .leaf = leaf};
    if (uses_array(node->backend)) {
        /* The extra slot holds a transient overflow before a split. */
        node->array = malloc((tree->order + 1) * sizeof(Entry));
        if (!node->array) {
            free(node);
            return NULL;
        }
    } else {
        node->head = new_tower(tree->config.max_height);
        if (!node->head) {
            free(node);
            return NULL;
        }
        node->head->height = 1;  /* Only search active levels. */
    }
    return node;
}

static Entry *first(const Node *node)
{
    if (!node->count) {
        return NULL;
    }
    return uses_array(node->backend) ? node->array : &node->head->next[0]->entry;
}

static Entry *successor(const Node *node, Entry *entry)
{
    if (uses_array(node->backend)) {
        return entry + 1 == node->array + node->count ? NULL : entry + 1;
    }
    /* Entry is the initial member of Tower. */
    Tower *next = ((Tower *)entry)->next[0];
    return next ? &next->entry : NULL;
}

static void destroy_node(Node *node)
{
    if (!node) {
        return;
    }
    if (!node->leaf) {
        for (Entry *e = first(node); e; e = successor(node, e)) {
            destroy_node(e->child);
        }
    }
    if (uses_array(node->backend)) {
        free(node->array);
    } else {
        Tower *tower = node->head;
        while (tower) {
            Tower *next = tower->next[0];
            free(tower);
            tower = next;
        }
    }
    free(node);
}

BPTree *bpt_create(size_t order, BPTBackend backend, uint32_t seed)
{
    if (order < 3 || order > INT_MAX || order >= SIZE_MAX / sizeof(Entry) ||
        backend < BPT_SKIP_LIST || backend > BPT_ARRAY_BINARY) {
        return NULL;
    }
    BPTree *tree = malloc(sizeof(*tree));
    if (!tree) {
        return NULL;
    }
    *tree = (BPTree){.order = order, .backend = backend, .state = seed,
                     .config = skip_list_default_config(seed), .stats.height = 1};
    tree->config.max_height = 1;
    if (backend == BPT_SKIP_LIST) {
        tree->config.height = skip_list_geometric_height;
        for (size_t n = order - 1; n; n >>= 1) {
            ++tree->config.max_height;
        }
    }
    tree->root = new_node(tree, true);
    if (!tree->root) {
        free(tree);
        return NULL;
    }
    return tree;
}

BPTree *bpt_create_learned(size_t order, uint32_t seed, SkipListPrediction prediction)
{
    if (!prediction.population || !prediction.frequency) {
        return NULL;
    }
    BPTree *tree = bpt_create(order, BPT_SKIP_LIST, seed);
    if (tree) {
        tree->config.prediction = prediction;
        tree->config.height = skip_list_learned_height;
    }
    return tree;
}

void bpt_destroy(BPTree *tree)
{
    if (tree) {
        destroy_node(tree->root);
        free(tree);
    }
}

BPTStats bpt_stats(const BPTree *tree)
{
    return tree->stats;
}

typedef struct {
    Entry *left;   /* Last key < target, omitted on an early exact hit. */
    Entry *right;  /* First key >= target. */
} Gap;

static Gap locate(const Node *node, int key, Tower **prev)
{
    if (uses_array(node->backend)) {
        size_t lo = 0, hi = node->count;
        if (node->backend == BPT_ARRAY_BINARY) {
            while (lo < hi) {
                size_t mid = lo + (hi - lo) / 2;
                if (node->array[mid].key < key) {
                    lo = mid + 1;
                } else {
                    hi = mid;
                }
            }
        } else {
            while (lo < hi && node->array[lo].key < key) {
                ++lo;
            }
        }
        return (Gap){lo ? &node->array[lo - 1] : NULL,
                     lo < node->count ? &node->array[lo] : NULL};
    }

    Tower *cur = node->head;
    for (int level = cur->height - 1; level >= 0; --level) {
        while (cur->next[level] && cur->next[level]->entry.key < key) {
            cur = cur->next[level];
        }
        if (!prev && cur->next[level] && cur->next[level]->entry.key == key) {
            return (Gap){NULL, &cur->next[level]->entry};
        }
        if (prev) {
            prev[level] = cur;
        }
    }
    return (Gap){cur == node->head ? NULL : &cur->entry,
                 cur->next[0] ? &cur->next[0]->entry : NULL};
}

static Entry *route(const Node *node, int key)
{
    Gap gap = locate(node, key, NULL);
    if (!gap.left || (gap.right && gap.right->key == key)) {
        return gap.right;
    }
    return gap.left;
}

bool bpt_contains(const BPTree *tree, int key)
{
    Node *node = tree->root;
    while (!node->leaf) {
        node = route(node, key)->child;
    }
    Entry *e = locate(node, key, NULL).right;
    return e && e->key == key;
}

static void trim(Node *node)
{
    Tower *head = node->head;
    while (head->height > 1 && !head->next[head->height - 1]) {
        --head->height;
    }
}

/* Splice in an already allocated entry. Arrays need no tower. */
static void put(Node *node, Entry entry, Tower *tower, Gap gap, Tower **prev)
{
    if (uses_array(node->backend)) {
        Entry *end = node->array + node->count;
        Entry *at = gap.right ? gap.right : end;
        memmove(at + 1, at, (size_t)(end - at) * sizeof(*at));
        *at = entry;
    } else {
        tower->entry = entry;
        for (int i = node->head->height; i < tower->height; ++i) {
            prev[i] = node->head;
        }
        if (tower->height > node->head->height) {
            node->head->height = tower->height;
        }
        for (int i = 0; i < tower->height; ++i) {
            tower->next[i] = prev[i]->next[i];
            prev[i]->next[i] = tower;
        }
    }
    ++node->count;
}

static void add(Node *node, Entry entry, Tower *tower)
{
    Tower *prev[SKIP_LIST_MAX_HEIGHT];
    Gap gap = locate(node, entry.key, prev);
    put(node, entry, tower, gap, prev);
}

/* Return the detached tower for reuse when borrowing from a sibling. */
static Tower *detach(Node *node, Entry *at, Tower **prev)
{
    --node->count;
    if (uses_array(node->backend)) {
        size_t remaining = node->count - (size_t)(at - node->array);
        memmove(at, at + 1, remaining * sizeof(*at));
        return NULL;
    }
    Tower *tower = (Tower *)at;
    for (int i = 0; i < tower->height; ++i) {
        prev[i]->next[i] = tower->next[i];
    }
    trim(node);
    return tower;
}

static void split(Node *left, Node *right)
{
    size_t keep = left->count / 2;
    right->count = left->count - keep;
    if (uses_array(left->backend)) {
        memcpy(right->array, left->array + keep, right->count * sizeof(Entry));
    } else {
        Tower *pivot = left->head->next[0];
        for (size_t i = 0; i < keep; ++i) {
            pivot = pivot->next[0];
        }
        Tower *prev[SKIP_LIST_MAX_HEIGHT];
        locate(left, pivot->entry.key, prev);
        right->head->height = left->head->height;
        for (int i = 0; i < left->head->height; ++i) {
            right->head->next[i] = prev[i]->next[i];
            prev[i]->next[i] = NULL;
        }
        trim(left);
        trim(right);
    }
    left->count = keep;
    if (left->leaf) {
        right->next_leaf = left->next_leaf;
        left->next_leaf = right;
    }
}

typedef struct {
    Node *node;
    Entry *edge;       /* Entry in this node leading to the next level. */
    Node *right;       /* Reserved only for a split. */
    Tower *promotion;
} Frame;

static bool reserve_entry(BPTree *tree, int key, Tower **out)
{
    *out = NULL;
    if (uses_array(tree->backend)) {
        return true;
    }
    int height = tree->backend == BPT_LINKED_LIST ? 1 :
        tree->config.height(key, &tree->config, &tree->state);
    *out = new_tower(height);
    return *out != NULL;
}

/* The new right minimum is the median after inserting the pending entry.
   Predict it before mutation so allocation failure can still roll back. */
static int split_minimum(const Node *node, int incoming)
{
    size_t keep = (node->count + 1) / 2;
    Entry *left = first(node);
    for (size_t i = 1; i < keep; ++i) {
        left = successor(node, left);
    }
    if (incoming < left->key) {
        return left->key;
    }
    int right = successor(node, left)->key;
    return incoming < right ? incoming : right;
}

BPTInsertResult bpt_insert(BPTree *tree, int key)
{
    /* Each internal node has at least two children. */
    Frame path[sizeof(size_t) * CHAR_BIT];
    size_t depth = 0;
    Node *node = tree->root;
    while (!node->leaf) {
        Entry *edge = route(node, key);
        path[depth++] = (Frame){.node = node, .edge = edge};
        node = edge->child;
    }
    path[depth] = (Frame){.node = node};
    Tower *prev[SKIP_LIST_MAX_HEIGHT];
    Gap gap = locate(node, key, prev);
    if (gap.right && gap.right->key == key) {
        return BPT_EXISTS;
    }

    /* Only the consecutive full nodes above and including the leaf split.
       Reserve everything before touching the tree, including a possible root. */
    uint32_t saved = tree->state;
    Tower *record, *left_entry = NULL;
    Node *new_root = NULL;
    if (!reserve_entry(tree, key, &record)) {
        goto failed;
    }
    int incoming = key;
    for (size_t i = depth + 1; i > 0; --i) {
        Frame *f = &path[i - 1];
        if (f->node->count < tree->order) {
            break;
        }
        f->right = new_node(tree, f->node->leaf);
        if (tree->config.height == skip_list_learned_height) {
            incoming = split_minimum(f->node, incoming);
        }
        if (!f->right || !reserve_entry(tree, incoming, &f->promotion)) {
            goto failed;
        }
        if (i == 1) {
            new_root = new_node(tree, false);
            int minimum = first(f->node)->key;
            if (!new_root || !reserve_entry(tree, key < minimum ? key : minimum, &left_entry)) {
                goto failed;
            }
        }
    }

    put(node, (Entry){key, NULL}, record, gap, prev);
    ++tree->stats.size;
    for (size_t i = depth + 1; i > 0; --i) {
        Frame *f = &path[i - 1];
        if (i > 1) {
            path[i - 2].edge->key = first(f->node)->key;
        }
        if (f->right) {
            split(f->node, f->right);
            ++tree->stats.splits;
            if (i == 1) {
                add(new_root, (Entry){first(f->node)->key, f->node}, left_entry);
                tree->root = new_root;
                ++tree->stats.height;
            }
            Node *parent = i == 1 ? new_root : path[i - 2].node;
            add(parent, (Entry){first(f->right)->key, f->right}, f->promotion);
        }
    }
    return BPT_INSERTED;

failed:
    tree->state = saved;
    free(record);
    free(left_entry);
    destroy_node(new_root);
    for (size_t i = 0; i <= depth; ++i) {
        destroy_node(path[i].right);
        free(path[i].promotion);
    }
    return BPT_NO_MEMORY;
}

/* Concatenate two ordered ranges without reinserting the right entries. */
static void join(Node *left, Node *right)
{
    if (uses_array(left->backend)) {
        memcpy(left->array + left->count, right->array, right->count * sizeof(Entry));
    } else {
        Tower *prev[SKIP_LIST_MAX_HEIGHT];
        locate(left, first(right)->key, prev);
        for (int i = 0; i < right->head->height; ++i) {
            Tower *tail = i < left->head->height ? prev[i] : left->head;
            tail->next[i] = right->head->next[i];
            right->head->next[i] = NULL;
        }
        if (right->head->height > left->head->height) {
            left->head->height = right->head->height;
        }
    }
    left->count += right->count;
    left->next_leaf = right->next_leaf;
    right->count = 0;
    destroy_node(right);
}

static void rebalance(BPTree *tree, Node *parent, Entry *edge)
{
    Tower *prev[SKIP_LIST_MAX_HEIGHT];
    Entry *previous = locate(parent, edge->key, prev).left;
    Entry *left = previous ? previous : edge;
    Entry *right = previous ? edge : successor(parent, edge);
    Node *sibling = previous ? left->child : right->child;
    if (sibling->count > (tree->order + 1) / 2) {
        /* Borrow the nearest boundary entry, preserving its height. */
        Entry *boundary = previous ? route(sibling, INT_MAX) : first(sibling);
        Entry moved = *boundary;
        locate(sibling, moved.key, prev);
        Tower *tower = detach(sibling, boundary, prev);
        add(edge->child, moved, tower);
        right->key = first(right->child)->key;
        ++tree->stats.borrows;
    } else {
        locate(parent, right->key, prev);
        join(left->child, right->child);
        free(detach(parent, right, prev));
        ++tree->stats.merges;
    }
}

static bool erase(BPTree *tree, Node *node, int key)
{
    if (node->leaf) {
        Tower *prev[SKIP_LIST_MAX_HEIGHT];
        Entry *e = locate(node, key, prev).right;
        if (!e || e->key != key) {
            return false;
        }
        free(detach(node, e, prev));
        return true;
    }

    Entry *edge = route(node, key);
    if (!erase(tree, edge->child, key)) {
        return false;
    }
    /* With order >= 3 an underfull child still has at least one entry. */
    edge->key = first(edge->child)->key;
    if (edge->child->count < (tree->order + 1) / 2) {
        rebalance(tree, node, edge);
    }
    return true;
}

bool bpt_delete(BPTree *tree, int key)
{
    if (!erase(tree, tree->root, key)) {
        return false;
    }
    --tree->stats.size;
    Node *root = tree->root;
    if (!root->leaf && root->count == 1) {
        tree->root = first(root)->child;
        root->count = 0;
        destroy_node(root);
        --tree->stats.height;
    }
    return true;
}

/* Check that every tower occurs on exactly its own levels, in leaf order. */
static bool valid_levels(const Node *node, int max_height)
{
    Tower *head = node->head;
    if (head->height < 1 || head->height > max_height ||
        (head->height > 1 && !head->next[head->height - 1])) {
        return false;
    }
    Tower *last[SKIP_LIST_MAX_HEIGHT];
    for (int i = 0; i < max_height; ++i) {
        last[i] = head;
    }
    size_t n = 0;
    for (Tower *t = head->next[0]; t; t = t->next[0]) {
        if (++n > node->count || t->height < 1 || t->height > head->height) {
            return false;
        }
        for (int i = 0; i < t->height; ++i) {
            if (last[i]->next[i] != t) {
                return false;
            }
            last[i] = t;
        }
    }
    for (int i = 0; i < max_height; ++i) {
        if (last[i]->next[i]) {
            return false;
        }
    }
    return n == node->count;
}

typedef struct {
    Node *previous_leaf;
    int last_key;
    size_t keys;
} Check;

static bool validate_node(const BPTree *tree, Node *node, size_t level, Check *check)
{
    size_t minimum = node == tree->root ? (node->leaf ? 0 : 2) : (tree->order + 1) / 2;
    if (node->backend != tree->backend || node->count < minimum || node->count > tree->order ||
        level > tree->stats.height || node->leaf != (level == tree->stats.height)) {
        return false;
    }
    if (!uses_array(node->backend) && !valid_levels(node, tree->config.max_height)) {
        return false;
    }
    if (node->leaf) {
        if (check->previous_leaf && check->previous_leaf->next_leaf != node) {
            return false;
        }
        check->previous_leaf = node;
    }
    for (Entry *e = first(node); e; e = successor(node, e)) {
        if (node->leaf) {
            if (e->child || (check->keys && e->key <= check->last_key)) {
                return false;
            }
            check->last_key = e->key;
            ++check->keys;
        } else if (!e->child || !validate_node(tree, e->child, level + 1, check) ||
                   e->key != first(e->child)->key) {
            return false;
        }
    }
    return true;
}

bool bpt_validate(const BPTree *tree)
{
    Check check = {0};
    return validate_node(tree, tree->root, 1, &check) &&
           check.keys == tree->stats.size && !check.previous_leaf->next_leaf;
}
