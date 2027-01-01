#ifdef __MINGW32__
#define __USE_MINGW_ANSI_STDIO 1
#endif
#include "skip_list.h"
#include "benchmark_history.h"

#include <errno.h>
#include <inttypes.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

/* High-resolution batch timer: uses the hardware monotonic performance counter
   on Windows and standard processor clock ticks on POSIX platforms. */
#ifdef _WIN32
#include <windows.h>
typedef uint64_t BenchTimestamp;
static BenchTimestamp bench_now(void)
{
    LARGE_INTEGER counter;
    QueryPerformanceCounter(&counter);
    return (uint64_t)counter.QuadPart;
}
static double elapsed_ms(BenchTimestamp start)
{
    LARGE_INTEGER freq;
    QueryPerformanceFrequency(&freq);
    return 1000.0 * (double)(bench_now() - start) / (double)freq.QuadPart;
}
#else
typedef clock_t BenchTimestamp;
static BenchTimestamp bench_now(void)
{
    return clock();
}
static double elapsed_ms(BenchTimestamp start)
{
    return 1000.0 * (clock() - start) / CLOCKS_PER_SEC;
}
#endif

#ifdef BENCHMARK_SPAN
#define BENCHMARK_VARIANT "span"
#endif

#ifndef BENCHMARK_VARIANT
#define BENCHMARK_VARIANT "geometric"
#endif

static void usage(FILE *out)
{
    fprintf(out, "Usage: benchmark [-n N] [-p P] [-h MAX_HEIGHT] [-s SEED] [--order ORDER]\n"
                 "                 [--miss] [--learned] [--order-stats] [--keys K1 K2 ...]\n"
                 "  -n, --n           number of keys (default 100000)\n"
                 "  -p, --p           probability in [0,1] (default runs 0.25, 0.5, 0.75)\n"
                 "  -h, --max-height  height limit 1..%d (default %d)\n"
                 "  -s, --seed        unsigned 32-bit skip list seed (default 42)\n"
                 "  --order           insertion order: random, asc, or desc (default random)\n"
                 "  --miss            also measure unsuccessful lookup time on interleaved odd keys\n"
                 "  --learned         compare random and frequency-guided towers on hot queries\n"
                 "  --order-stats     time rank, select and range count on up to 1000 keys\n"
                 "  --keys            distinct int keys in insertion order, must come last\n",
            SKIP_LIST_MAX_HEIGHT, SKIP_LIST_MAX_HEIGHT);
}

static bool parse_integer(const char *text, intmax_t min, intmax_t max, intmax_t *result)
{
    char *end;
    errno = 0;
    intmax_t value = strtoimax(text, &end, 10);
    if (errno || end == text || *end || value < min || value > max) {
        fprintf(stderr, "Expected an integer in [%" PRIdMAX ", %" PRIdMAX "], got '%s'\n",
                min, max, text);
        return false;
    }
    *result = value;
    return true;
}

static int compare_keys(const void *a, const void *b)
{
    int left = *(const int *)a;
    int right = *(const int *)b;
    return (left > right) - (left < right);
}

static void shuffle(int *keys, size_t count, uint32_t seed)
{
    for (size_t i = count; i > 1; --i) {
        seed = seed * UINT32_C(1664525) + UINT32_C(1013904223);
        size_t j = ((uint64_t)seed * i) >> 32;
        int tmp = keys[i - 1];
        keys[i - 1] = keys[j];
        keys[j] = tmp;
    }
}

static bool run_experiment(const SkipListConfig *config, const int *keys,
                           const int *queries, const int *misses, const int *deletes,
                           size_t count, bool order_stats)
{
    SkipList *list = skip_list_create_with_config(config);
    if (list == NULL) {
        return false;
    }

    BenchTimestamp start = bench_now();
    for (size_t i = 0; i < count; ++i) {
        if (skip_list_insert(list, keys[i]) != SKIP_LIST_INSERTED) {
            skip_list_destroy(list);
            return false;
        }
    }
    double insert_ms = elapsed_ms(start);

    start = bench_now();
    size_t hits = 0;
    for (size_t i = 0; i < count; ++i) {
        hits += skip_list_contains(list, queries[i]);
    }
    double search_ms = elapsed_ms(start);

    double miss_ms = 0.0;
    size_t false_hits = 0;
    if (misses != NULL) {
        start = bench_now();
        for (size_t i = 0; i < count; ++i) {
            false_hits += skip_list_contains(list, misses[i]);
        }
        miss_ms = elapsed_ms(start);
    }

    SkipListStats stats = skip_list_stats(list);
    size_t links = 0;
    for (int level = 0; level < stats.height; ++level) {
        links += stats.level_sizes[level];
    }

    enum { SAMPLE_LIMIT = 1000 };
    size_t samples = count < SAMPLE_LIMIT ? count : SAMPLE_LIMIT;
    double rank_ms = 0, select_ms = 0, range_ms = 0;
    if (order_stats) {
        size_t ranks[SAMPLE_LIMIT];
        start = bench_now();
        for (size_t i = 0; i < samples; ++i) {
            ranks[i] = skip_list_rank(list, queries[i]);
        }
        rank_ms = elapsed_ms(start);

        start = bench_now();
        for (size_t i = 0; i < samples; ++i) {
            int key;
            if (!skip_list_select(list, ranks[i], &key) || key != queries[i]) {
                skip_list_destroy(list);
                return false;
            }
        }
        select_ms = elapsed_ms(start);

        start = bench_now();
        for (size_t i = 0; i < samples; ++i) {
            if (skip_list_range_count(list, queries[i], INT_MAX) != count - ranks[i]) {
                skip_list_destroy(list);
                return false;
            }
        }
        range_ms = elapsed_ms(start);
    }

    start = bench_now();
    size_t removed = 0;
    for (size_t i = 0; i < count; ++i) {
        removed += skip_list_delete(list, deletes[i]);
    }
    double delete_ms = elapsed_ms(start);
    skip_list_destroy(list);
    if (hits != count || false_hits != 0 || removed != count || stats.level_sizes[0] != count) {
        return false;
    }
    printf("%s,%zu,%" PRIu32 ",%.15g,%d,%d,%.4f,%.4f,%.4f,%.4f",
           config->height == skip_list_learned_height ? BENCHMARK_VARIANT "_learned" : BENCHMARK_VARIANT,
           count, config->seed, config->p, config->max_height,
           stats.height, (double)links / count, insert_ms, search_ms, delete_ms);
    if (misses != NULL) {
        printf(",%.4f", miss_ms);
    }
    if (order_stats) {
        printf(",%zu,%.4f,%.4f,%.4f", samples, rank_ms, select_ms, range_ms);
    }
    putchar('\n');
    return true;
}

int main(int argc, char **argv)
{
    size_t count = 0;
    bool order_stats = false;
    bool learned = false;
    bool measure_miss = false;
    enum { ORDER_RANDOM, ORDER_ASC, ORDER_DESC } key_order = ORDER_RANDOM;
    QueryHistory history = {0};
    char **input = NULL;
    double probabilities[] = {0.25, 0.5, 0.75};
    size_t runs = sizeof(probabilities) / sizeof(probabilities[0]);
    SkipListConfig config = skip_list_default_config(42);
    config.height = skip_list_geometric_height;

    for (int i = 1; i < argc; ++i) {
        const char *option = argv[i];
        if (strcmp(option, "--help") == 0) {
            usage(stdout);
            return EXIT_SUCCESS;
        }
        if (strcmp(option, "--order-stats") == 0) {
            order_stats = true;
            continue;
        }
        if (strcmp(option, "--learned") == 0) {
            learned = true;
            continue;
        }
        if (strcmp(option, "--miss") == 0) {
            measure_miss = true;
            continue;
        }
        if (++i == argc) {
            usage(stderr);
            return EXIT_FAILURE;
        }
        const char *value = argv[i];
        intmax_t number;
        if (strcmp(option, "-n") == 0 || strcmp(option, "--n") == 0) {
            if (!parse_integer(value, 1, INT_MAX, &number)) {
                return EXIT_FAILURE;
            }
            count = (size_t)number;
        } else if (strcmp(option, "-p") == 0 || strcmp(option, "--p") == 0) {
            char *end;
            errno = 0;
            double p = strtod(value, &end);
            if (errno || end == value || *end || !(p >= 0 && p <= 1)) {
                fprintf(stderr, "Expected a probability in [0,1], got '%s'\n", value);
                return EXIT_FAILURE;
            }
            probabilities[0] = p;
            runs = 1;
        } else if (strcmp(option, "-h") == 0 || strcmp(option, "--max-height") == 0 ||
                   strcmp(option, "--max_height") == 0) {
            if (!parse_integer(value, 1, SKIP_LIST_MAX_HEIGHT, &number)) {
                return EXIT_FAILURE;
            }
            config.max_height = (int)number;
        } else if (strcmp(option, "-s") == 0 || strcmp(option, "--seed") == 0) {
            if (!parse_integer(value, 0, UINT32_MAX, &number)) {
                return EXIT_FAILURE;
            }
            config.seed = (uint32_t)number;
        } else if (strcmp(option, "--order") == 0) {
            if (strcmp(value, "random") == 0) {
                key_order = ORDER_RANDOM;
            } else if (strcmp(value, "asc") == 0) {
                key_order = ORDER_ASC;
            } else if (strcmp(value, "desc") == 0) {
                key_order = ORDER_DESC;
            } else {
                return EXIT_FAILURE;
            }
        } else if (strcmp(option, "--keys") == 0) {
            input = argv + i;
            if (count && count != (size_t)(argc - i)) {
                fputs("The number of keys must match n.\n", stderr);
                return EXIT_FAILURE;
            }
            count = (size_t)(argc - i);
            break;
        } else {
            usage(stderr);
            return EXIT_FAILURE;
        }
    }

    if (count == 0) {
        count = 100000;
    }
    int *keys = calloc(count, sizeof(*keys));
    int *queries = calloc(count, sizeof(*queries));
    int *misses = measure_miss ? calloc(count, sizeof(*misses)) : NULL;
    int *deletes = calloc(count, sizeof(*deletes));
    int status = EXIT_FAILURE;
    if (keys == NULL || queries == NULL || deletes == NULL || (measure_miss && misses == NULL)) {
        fputs("Cannot allocate benchmark data.\n", stderr);
        goto cleanup;
    }
    int stride = (measure_miss && !input) ? 2 : 1;
    for (size_t i = 0; i < count; ++i) {
        size_t idx = (key_order == ORDER_DESC && !input) ? (count - 1 - i) : i;
        intmax_t key = (intmax_t)idx * stride;
        if (input && !parse_integer(input[i], INT_MIN, INT_MAX, &key)) {
            goto cleanup;
        }
        keys[i] = (int)key;
        queries[i] = keys[i];
        deletes[i] = keys[i];
        if (misses != NULL) {
            misses[i] = (int)(i * 2 + 1);
        }
    }
    if (input) {
        qsort(queries, count, sizeof(*queries), compare_keys);
        for (size_t i = 1; i < count; ++i) {
            if (queries[i] == queries[i - 1]) {
                fprintf(stderr, "Duplicate key: %d\n", queries[i]);
                goto cleanup;
            }
        }
    } else if (key_order == ORDER_RANDOM) {
        shuffle(keys, count, 12345 + config.seed);
        memcpy(deletes, keys, count * sizeof(*deletes));
        shuffle(deletes, count, 54321 + config.seed);
    }
    shuffle(queries, count, 67890 + config.seed);
    if (misses != NULL) {
        shuffle(misses, count, 98765 + config.seed);
    }
    if (learned && !prepare_queries(&history, queries, count, 98765 + config.seed)) {
        fputs("Cannot allocate query history.\n", stderr);
        goto cleanup;
    }

    printf("variant,n,seed,p,max_height,height,mean_height,insert_ms,search_ms,delete_ms");
    if (measure_miss) {
        fputs(",miss_ms", stdout);
    }
    puts(order_stats ? ",samples,rank_ms,select_ms,range_count_ms" : "");
    for (size_t i = 0; i < runs; ++i) {
        config.p = probabilities[i];
        if (!run_experiment(&config, keys, queries, misses, deletes, count, order_stats)) {
            fprintf(stderr, "Experiment failed for p=%g\n", config.p);
            goto cleanup;
        }
        if (learned) {
            SkipListConfig guided = config;
            guided.prediction = (SkipListPrediction){count, historical_frequency, &history};
            guided.height = skip_list_learned_height;
            if (!run_experiment(&guided, keys, queries, misses, deletes, count, order_stats)) {
                fprintf(stderr, "Learned experiment failed for p=%g\n", config.p);
                goto cleanup;
            }
        }
    }
    status = EXIT_SUCCESS;

cleanup:
    free(history.entries);
    free(keys);
    free(queries);
    free(misses);
    free(deletes);
    return status;
}
