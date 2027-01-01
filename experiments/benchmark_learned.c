/* Benchmark for Learning-Augmented Skip Lists (Fu et al., 2025, Algorithm 1)
   under Uniform and Zipfian query workloads, measuring both latency (ns/query)
   and average pointer/key checks per search. */

#ifdef __MINGW32__
#define __USE_MINGW_ANSI_STDIO 1
#endif
#include <inttypes.h>
#include <math.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#ifdef _WIN32
#include <windows.h>
typedef uint64_t BenchTimestamp;
static BenchTimestamp bench_now(void)
{
    LARGE_INTEGER counter;
    QueryPerformanceCounter(&counter);
    return (uint64_t)counter.QuadPart;
}
static double ns_per_op(BenchTimestamp start, size_t ops)
{
    LARGE_INTEGER freq;
    QueryPerformanceFrequency(&freq);
    return 1e9 * (double)(bench_now() - start) / (double)freq.QuadPart / (double)ops;
}
#else
typedef clock_t BenchTimestamp;
static BenchTimestamp bench_now(void)
{
    return clock();
}
static double ns_per_op(BenchTimestamp start, size_t ops)
{
    return 1e9 * (double)(clock() - start) / CLOCKS_PER_SEC / (double)ops;
}
#endif

enum { MAX_H = 32 };

typedef struct LANode {
    int key;
    struct LANode *next[];
} LANode;

typedef struct {
    LANode *head;
    int height;
    uint32_t rng;
} LASkipList;

static uint32_t xorshift32(uint32_t *state)
{
    uint32_t x = *state == 0 ? 1u : *state;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *state = x;
    return x;
}

static double uniform01(uint32_t *state)
{
    return (double)xorshift32(state) / ((double)UINT32_MAX + 1.0);
}

static LANode *alloc_la_node(int key, int h)
{
    LANode *node = malloc(sizeof(*node) + (size_t)h * sizeof(node->next[0]));
    if (node != NULL) {
        node->key = key;
    }
    return node;
}

static LASkipList *la_create(uint32_t seed)
{
    LASkipList *list = malloc(sizeof(*list));
    if (!list) {
        return NULL;
    }
    list->head = alloc_la_node(0, MAX_H);
    if (!list->head) {
        free(list);
        return NULL;
    }
    for (int i = 0; i < MAX_H; ++i) {
        list->head->next[i] = NULL;
    }
    list->height = 1;
    list->rng = seed == 0 ? 1u : seed;
    return list;
}

static void la_destroy(LASkipList *list)
{
    if (!list) {
        return;
    }
    LANode *cur = list->head;
    while (cur) {
        LANode *next = cur->next[0];
        free(cur);
        cur = next;
    }
    free(list);
}

/* Algorithm 1 (Fu et al., 2025):
   Level 0 holds all n items (height >= 1).
   For level l >= 1: if predicted probability p_hat >= 2^(l-1) / n, promote
   deterministically; otherwise promote from level l-1 with probability 1/2. */
static int learned_height(LASkipList *list, double p_hat, size_t n, int cap)
{
    int h = 1;
    double scaled = p_hat * (double)n;
    while (h < cap && scaled >= (double)(UINT64_C(1) << (h - 1))) {
        ++h;
    }
    uint32_t bits = xorshift32(&list->rng);
    while (h < cap && (bits & 1u) == 0) {
        ++h;
        bits >>= 1;
    }
    return h;
}

static int oblivious_height(LASkipList *list, int cap)
{
    uint32_t bits = xorshift32(&list->rng);
    int h = 1;
    while (h < cap && (bits & 1u) == 0) {
        ++h;
        bits >>= 1;
    }
    return h;
}

static bool la_insert(LASkipList *list, int key, int height)
{
    LANode *prev[MAX_H];
    LANode *cur = list->head;
    for (int level = list->height - 1; level >= 0; --level) {
        while (cur->next[level] && cur->next[level]->key < key) {
            cur = cur->next[level];
        }
        prev[level] = cur;
    }
    if (cur->next[0] && cur->next[0]->key == key) {
        return false;
    }
    LANode *node = alloc_la_node(key, height);
    if (!node) {
        return false;
    }
    for (int level = list->height; level < height; ++level) {
        prev[level] = list->head;
    }
    for (int level = 0; level < height; ++level) {
        node->next[level] = prev[level]->next[level];
        prev[level]->next[level] = node;
    }
    if (height > list->height) {
        list->height = height;
    }
    return true;
}

/* Early-return exact-match lookup: returns immediately when target is matched
   on any upper or lower level. */
static bool la_contains_early(const LASkipList *list, int target)
{
    const LANode *cur = list->head;
    for (int level = list->height - 1; level >= 0; --level) {
        const LANode *next = cur->next[level];
        while (next != NULL && next->key < target) {
            cur = next;
            next = cur->next[level];
        }
        if (next != NULL && next->key == target) {
            return true;
        }
    }
    return false;
}

/* Untimed profiling pass counting key comparisons per search. */
static size_t la_search_steps(const LASkipList *list, int target)
{
    const LANode *cur = list->head;
    size_t checks = 0;
    for (int level = list->height - 1; level >= 0; --level) {
        const LANode *next = cur->next[level];
        while (next != NULL) {
            ++checks;
            if (next->key < target) {
                cur = next;
                next = cur->next[level];
            } else if (next->key == target) {
                return checks;
            } else {
                break;
            }
        }
    }
    return checks;
}

static size_t total_pointers(const LASkipList *list)
{
    size_t total = 0;
    for (int level = 0; level < list->height; ++level) {
        for (const LANode *p = list->head->next[level]; p != NULL; p = p->next[level]) {
            ++total;
        }
    }
    return total;
}

static void shuffle_ints(int *arr, size_t n, uint32_t *state)
{
    for (size_t i = n; i > 1; --i) {
        uint32_t r = xorshift32(state);
        size_t j = ((uint64_t)r * i) >> 32;
        int tmp = arr[i - 1];
        arr[i - 1] = arr[j];
        arr[j] = tmp;
    }
}

static size_t sample_cdf(const double *cdf, size_t n, double u)
{
    size_t lo = 0, hi = n - 1;
    while (lo < hi) {
        size_t mid = lo + (hi - lo) / 2;
        if (cdf[mid] < u) {
            lo = mid + 1;
        } else {
            hi = mid;
        }
    }
    return lo;
}

typedef enum {
    MODE_OBLIVIOUS = 0,
    MODE_LEARNED_EXACT = 1,
    MODE_LEARNED_NOISY = 2,
    MODE_LEARNED_ADVERSARIAL = 3
} OracleMode;

static const char *const mode_names[] = {
    "oblivious",
    "learned_exact",
    "learned_noisy",
    "learned_adversarial"
};

static void usage(FILE *out)
{
    fputs("Usage: benchmark_learned [-n keys] [-q queries] [-r repeats] [-s seed]\n"
          "  Evaluates oblivious and learning-augmented skip lists across Zipfian skews\n"
          "  under exact, noisy, and reversed frequency predictions.\n", out);
}

int main(int argc, char **argv)
{
    size_t n = 100000;
    size_t num_queries = 500000;
    int repeats = 5;
    uint32_t base_seed = 42;

    for (int i = 1; i < argc; ++i) {
        if (strcmp(argv[i], "--help") == 0) {
            usage(stdout);
            return EXIT_SUCCESS;
        } else if (strcmp(argv[i], "-n") == 0 && i + 1 < argc) {
            n = (size_t)strtoull(argv[++i], NULL, 10);
        } else if (strcmp(argv[i], "-q") == 0 && i + 1 < argc) {
            num_queries = (size_t)strtoull(argv[++i], NULL, 10);
        } else if (strcmp(argv[i], "-r") == 0 && i + 1 < argc) {
            repeats = atoi(argv[++i]);
        } else if (strcmp(argv[i], "-s") == 0 && i + 1 < argc) {
            base_seed = (uint32_t)strtoul(argv[++i], NULL, 10);
        } else {
            usage(stderr);
            return EXIT_FAILURE;
        }
    }

    /* Height cap ~ ceil(log2(n)) + 4 so O(log n) worst-oracle bound holds tightly */
    int cap = 4;
    for (size_t t = n; t > 1; t >>= 1) {
        ++cap;
    }
    if (cap > MAX_H) {
        cap = MAX_H;
    }

    const double skews[] = {0.0, 0.8, 1.0, 1.37, 1.8};
    const size_t num_skews = sizeof(skews) / sizeof(skews[0]);

    int *insert_keys = malloc(n * sizeof(int));
    int *rank_perm = malloc(n * sizeof(int));
    double *true_prob = malloc(n * sizeof(double));
    double *pred_prob = malloc(n * sizeof(double));
    double *cdf = malloc(n * sizeof(double));
    int *queries = malloc(num_queries * sizeof(int));
    if (!insert_keys || !rank_perm || !true_prob || !pred_prob || !cdf || !queries) {
        fputs("Allocation failed\n", stderr);
        return EXIT_FAILURE;
    }

    puts("variant,n,queries,skew,seed,height,mean_height,insert_ns,query_ns,mean_checks,entropy_bits");

    for (size_t sk = 0; sk < num_skews; ++sk) {
        double s = skews[sk];
        for (int r = 0; r < repeats; ++r) {
            uint32_t seed = base_seed + (uint32_t)r;
            uint32_t dist_rng = seed * 2654435761u + 17u;

            for (size_t i = 0; i < n; ++i) {
                insert_keys[i] = (int)i;
                rank_perm[i] = (int)i;
            }
            shuffle_ints(insert_keys, n, &dist_rng);
            /* Assign Zipfian popularity ranks randomly across key space so hot keys
               are not clustered at key 0 (which would artificially favor HEAD). */
            shuffle_ints(rank_perm, n, &dist_rng);

            double sum_w = 0.0;
            for (size_t rank = 0; rank < n; ++rank) {
                double w = (s == 0.0) ? 1.0 : 1.0 / pow((double)(rank + 1), s);
                true_prob[rank_perm[rank]] = w;
                sum_w += w;
            }
            double cumulative = 0.0;
            double entropy = 0.0;
            for (size_t k = 0; k < n; ++k) {
                true_prob[k] /= sum_w;
                cumulative += true_prob[k];
                cdf[k] = cumulative;
                if (true_prob[k] > 0.0) {
                    entropy -= true_prob[k] * (log(true_prob[k]) / log(2.0));
                }
            }
            cdf[n - 1] = 1.0;

            for (size_t q = 0; q < num_queries; ++q) {
                size_t chosen = sample_cdf(cdf, n, uniform01(&dist_rng));
                queries[q] = (int)chosen;
            }

            for (int m = 0; m < 4; ++m) {
                OracleMode mode = (OracleMode)m;
                uint32_t noise_rng = seed * 747796405u + 99u;

                if (mode == MODE_LEARNED_EXACT) {
                    memcpy(pred_prob, true_prob, n * sizeof(double));
                } else if (mode == MODE_LEARNED_NOISY) {
                    /* Noisy oracle: log-uniform [0.25x, 4x] multiplicative error + 10% rank swaps */
                    double psum = 0.0;
                    for (size_t k = 0; k < n; ++k) {
                        double factor = pow(4.0, 2.0 * uniform01(&noise_rng) - 1.0);
                        pred_prob[k] = true_prob[k] * factor;
                    }
                    size_t swaps = n / 20;
                    for (size_t sw = 0; sw < swaps; ++sw) {
                        size_t a = xorshift32(&noise_rng) % n;
                        size_t b = xorshift32(&noise_rng) % n;
                        double tmp = pred_prob[a];
                        pred_prob[a] = pred_prob[b];
                        pred_prob[b] = tmp;
                    }
                    for (size_t k = 0; k < n; ++k) {
                        psum += pred_prob[k];
                    }
                    for (size_t k = 0; k < n; ++k) {
                        pred_prob[k] /= psum;
                    }
                } else if (mode == MODE_LEARNED_ADVERSARIAL) {
                    /* Completely reversed predictions: coldest keys predicted hottest */
                    for (size_t rank = 0; rank < n; ++rank) {
                        pred_prob[rank_perm[n - 1 - rank]] = true_prob[rank_perm[rank]];
                    }
                }

                LASkipList *list = la_create(seed);
                if (!list) {
                    return EXIT_FAILURE;
                }

                BenchTimestamp t0 = bench_now();
                for (size_t i = 0; i < n; ++i) {
                    int key = insert_keys[i];
                    int h = (mode == MODE_OBLIVIOUS)
                                ? oblivious_height(list, cap)
                                : learned_height(list, pred_prob[key], n, cap);
                    if (!la_insert(list, key, h)) {
                        la_destroy(list);
                        return EXIT_FAILURE;
                    }
                }
                double insert_ns = ns_per_op(t0, n);

                size_t hits = 0;
                t0 = bench_now();
                for (size_t q = 0; q < num_queries; ++q) {
                    hits += la_contains_early(list, queries[q]);
                }
                double query_ns = ns_per_op(t0, num_queries);
                if (hits != num_queries) {
                    fprintf(stderr, "Hit mismatch: %zu vs %zu\n", hits, num_queries);
                    la_destroy(list);
                    return EXIT_FAILURE;
                }

                size_t sample_q = num_queries < 20000 ? num_queries : 20000;
                size_t total_checks = 0;
                for (size_t q = 0; q < sample_q; ++q) {
                    total_checks += la_search_steps(list, queries[q]);
                }
                double mean_checks = (double)total_checks / (double)sample_q;
                double mean_h = (double)total_pointers(list) / (double)n;

                printf("%s,%zu,%zu,%.2f,%" PRIu32 ",%d,%.4f,%.2f,%.2f,%.3f,%.3f\n",
                       mode_names[mode], n, num_queries, s, seed, list->height,
                       mean_h, insert_ns, query_ns, mean_checks, entropy);

                la_destroy(list);
            }
        }
    }

    free(insert_keys);
    free(rank_perm);
    free(true_prob);
    free(pred_prob);
    free(cdf);
    free(queries);
    return EXIT_SUCCESS;
}
