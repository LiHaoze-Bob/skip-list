#ifdef __MINGW32__
#define __USE_MINGW_ANSI_STDIO 1
#endif
#include "bptree.h"
#include "benchmark_history.h"

#include <errno.h>
#include <inttypes.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

/* High-resolution batch timer returning average nanoseconds per operation. */
#ifdef _WIN32
#include <windows.h>
typedef uint64_t BenchTimestamp;
static BenchTimestamp bench_now(void)
{
    LARGE_INTEGER counter;
    QueryPerformanceCounter(&counter);
    return (uint64_t)counter.QuadPart;
}
static double ns_per_op(BenchTimestamp start, size_t n)
{
    LARGE_INTEGER freq;
    QueryPerformanceFrequency(&freq);
    return 1e9 * (double)(bench_now() - start) / (double)freq.QuadPart / (double)n;
}
#else
typedef clock_t BenchTimestamp;
static BenchTimestamp bench_now(void)
{
    return clock();
}
static double ns_per_op(BenchTimestamp start, size_t n)
{
    return 1e9 * (double)(clock() - start) / CLOCKS_PER_SEC / n;
}
#endif

static const char *const names[] = {
    [BPT_SKIP_LIST] = "skip_list",
    [BPT_LINKED_LIST] = "linked_list",
    [BPT_ARRAY_LINEAR] = "array_linear",
    [BPT_ARRAY_BINARY] = "array_binary"
};
enum { BACKENDS = sizeof(names) / sizeof(names[0]) };

static void shuffle(int *keys, size_t n, uint32_t *state)
{
    for (size_t i = n; i > 1; --i) {
        *state = *state * UINT32_C(1664525) + UINT32_C(1013904223);
        size_t j = ((uint64_t)*state * i) >> 32;
        int tmp = keys[i - 1];
        keys[i - 1] = keys[j];
        keys[j] = tmp;
    }
}

static bool measure(BPTBackend backend, size_t order, uint32_t seed, size_t n,
                    const int *insert, const int *query, const int *remove_keys,
                    BPTStats *reference, const QueryHistory *history)
{
    BPTree *tree;
    if (history) {
        SkipListPrediction prediction = {n, historical_frequency, history};
        tree = bpt_create_learned(order, seed, prediction);
    } else {
        tree = bpt_create(order, backend, seed);
    }
    if (!tree) {
        return false;
    }
    BenchTimestamp start = bench_now();
    for (size_t i = 0; i < n; ++i) {
        if (bpt_insert(tree, insert[i]) != BPT_INSERTED) {
            bpt_destroy(tree);
            return false;
        }
    }
    double insert_ns = ns_per_op(start, n);
    BPTStats built = bpt_stats(tree);
    if (built.size != n || !bpt_validate(tree)) {
        bpt_destroy(tree);
        return false;
    }

    size_t hits = 0, false_hits = 0, removed = 0;
    start = bench_now();
    for (size_t i = 0; i < n; ++i) {
        hits += bpt_contains(tree, query[i]);
    }
    double hit_ns = ns_per_op(start, n);

    start = bench_now();
    for (size_t i = 0; i < n; ++i) {
        false_hits += bpt_contains(tree, query[i] + 1);
    }
    double miss_ns = ns_per_op(start, n);

    start = bench_now();
    for (size_t i = 0; i < n; ++i) {
        removed += bpt_delete(tree, remove_keys[i]);
    }
    double delete_ns = ns_per_op(start, n);
    BPTStats final = bpt_stats(tree);
    bool valid = hits == n && !false_hits && removed == n && !final.size &&
                 final.height == 1 && final.merges == built.splits && bpt_validate(tree);
    bpt_destroy(tree);
    if (!valid) {
        return false;
    }

    /* Identical input and balancing rules must produce identical event counts. */
    final.height = built.height;
    if (reference->height && (reference->height != built.height ||
        reference->splits != final.splits || reference->borrows != final.borrows ||
        reference->merges != final.merges)) {
        return false;
    }
    *reference = final;
    printf("%s,%zu,%zu,%" PRIu32 ",%zu,%zu,%zu,%zu,%.2f,%.2f,%.2f,%.2f\n",
           history ? "skip_list_learned" : names[backend], n, order, seed,
           built.height, final.splits, final.borrows,
           final.merges, insert_ns, hit_ns, miss_ns, delete_ns);
    return true;
}

static bool parse(const char *arg, intmax_t min, intmax_t max, intmax_t *value)
{
    char *end;
    errno = 0;
    *value = strtoimax(arg, &end, 10);
    return !errno && end != arg && !*end && *value >= min && *value <= max;
}

static void usage(FILE *out)
{
    fputs("Usage: benchmark_bptree [-n keys] [-m order] [-r repeats] [-s seed] [--learned]\n"
          "  --learned compares ordinary and learned skip list nodes on hot queries.\n"
          "Defaults: 30000 keys, orders 16/128/1024/4096, 3 repeats, seed 42.\n", out);
}

int main(int argc, char **argv)
{
    size_t n = 30000, orders[] = {16, 128, 1024, 4096};
    size_t count = sizeof(orders) / sizeof(orders[0]);
    uint32_t initial = 42;
    int repeats = 3;
    bool learned = false;
    for (int i = 1; i < argc; ++i) {
        const char *option = argv[i];
        intmax_t value;
        if (!strcmp(option, "--help")) {
            usage(stdout);
            return EXIT_SUCCESS;
        }
        if (!strcmp(option, "--learned")) {
            learned = true;
            continue;
        }
        if (++i >= argc) {
            usage(stderr);
            return EXIT_FAILURE;
        }
        if (!strcmp(option, "-n") && parse(argv[i], 1, INT_MAX / 2, &value)) {
            n = (size_t)value;
        } else if (!strcmp(option, "-m") && parse(argv[i], 3, INT_MAX, &value)) {
            count = 1;
            orders[0] = (size_t)value;
        } else if (!strcmp(option, "-r") && parse(argv[i], 1, INT_MAX, &value)) {
            repeats = (int)value;
        } else if (!strcmp(option, "-s") && parse(argv[i], 0, UINT32_MAX, &value)) {
            initial = (uint32_t)value;
        } else {
            usage(stderr);
            return EXIT_FAILURE;
        }
    }

    if (n > SIZE_MAX / sizeof(int) / 3) {
        return EXIT_FAILURE;
    }
    int *insert = malloc(3 * n * sizeof(int));
    if (!insert) {
        perror("malloc");
        return EXIT_FAILURE;
    }
    int *query = insert + n, *remove_keys = query + n;
    puts("backend,n,order,seed,height,splits,borrows,merges,insert_ns,hit_ns,miss_ns,delete_ns");
    for (int r = 0; r < repeats; ++r) {
        uint32_t seed = initial + (uint32_t)r;
        uint32_t state = seed;
        for (size_t i = 0; i < n; ++i) {
            insert[i] = query[i] = remove_keys[i] = (int)(2 * i);
        }
        shuffle(insert, n, &state);
        shuffle(query, n, &state);
        shuffle(remove_keys, n, &state);
        QueryHistory history = {0};
        if (learned && !prepare_queries(&history, query, n, state)) {
            free(insert);
            return EXIT_FAILURE;
        }
        int variants = learned ? 2 : BACKENDS;
        for (size_t m = 0; m < count; ++m) {
            BPTStats reference = {0};
            for (int b = 0; b < variants; ++b) {
                int index = (b + r % variants) % variants;
                BPTBackend backend = learned ? BPT_SKIP_LIST : (BPTBackend)index;
                const QueryHistory *model = learned && index == 1 ? &history : NULL;
                if (!measure(backend, orders[m], seed, n, insert, query, remove_keys, &reference, model)) {
                    fprintf(stderr, "Benchmark failed: %s, order %zu, seed %" PRIu32 "\n",
                            model ? "skip_list_learned" : names[backend], orders[m], seed);
                    free(history.entries);
                    free(insert);
                    return EXIT_FAILURE;
                }
            }
        }
        free(history.entries);
    }
    free(insert);
    return EXIT_SUCCESS;
}
