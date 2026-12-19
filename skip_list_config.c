#include "skip_list.h"

static uint32_t xorshift32(uint32_t *state)
{
    uint32_t bits = *state == 0 ? 1 : *state;
    bits ^= bits << 13;
    bits ^= bits >> 17;
    bits ^= bits << 5;
    *state = bits;
    return bits;
}

int skip_list_geometric_height(int key, const SkipListConfig *config, uint32_t *state)
{
    (void)key;
    int height = 1;
    double threshold = config->p * ((double)UINT32_MAX + 1.0);
    while (height < config->max_height && config->random(state) < threshold) {
        ++height;
    }
    return height;
}

static int default_height(int key, const SkipListConfig *config, uint32_t *state)
{
    if (config->p != 0.5) {
        return skip_list_geometric_height(key, config, state);
    }
    uint32_t bits = config->random(state);
    int height = 1;
    while (height < config->max_height && (bits & 1u) == 0) {
        ++height;
        bits >>= 1;
    }
    return height;
}

SkipListConfig skip_list_default_config(uint32_t seed)
{
    return (SkipListConfig){
        .seed = seed,
        .max_height = SKIP_LIST_MAX_HEIGHT,
        .p = 0.5,
        .random = xorshift32,
        .height = default_height,
    };
}

SkipList *skip_list_create(uint32_t seed)
{
    SkipListConfig config = skip_list_default_config(seed);
    return skip_list_create_with_config(&config);
}

bool skip_list_config_valid(const SkipListConfig *config)
{
    return config != NULL && config->max_height >= 1 &&
           config->max_height <= SKIP_LIST_MAX_HEIGHT &&
           config->p >= 0 && config->p <= 1 &&
           config->random != NULL && config->height != NULL;
}
