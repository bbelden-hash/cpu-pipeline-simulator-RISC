
#include "../architectureLayer/cache.h"
#include "../architectureLayer/machine_state.h"
#include <stddef.h>

#define FA_CAPACITY (NUM_SETS * NUM_WAYS)
#define NUM_BLOCKS (NUM_MEM_LOCATIONS / BLOCK_SIZE)

static FA_CacheLine FA_CACHE[FA_CAPACITY] = {0};

static uint64_t FA_time = 0;

/* tracks whether each memory block has been accessed before */
static int seen_blocks[NUM_BLOCKS] = {0};

int classify_cache_access(uint32_t address, int actual_hit, uint64_t *compulsory, uint64_t *capacity, uint64_t *conflict) {
    uint32_t block = address / BLOCK_SIZE;

    /* validate inputs and block number */
    if (block >= NUM_BLOCKS || compulsory == NULL || capacity == NULL || conflict == NULL) {
        return -1;
    }

    int seen = seen_blocks[block];
    int fa_hit = -1;

    /* search the fully associative reference cache */
    for (int i = 0; i < FA_CAPACITY; i++) {
        if (FA_CACHE[i].valid && FA_CACHE[i].block == block) {
            fa_hit = i;
            break;
        }
    }

    /* classify an actual L1 miss */
    if (!actual_hit) {
        if (!seen) {
            (*compulsory)++;
        }
        else if (fa_hit == -1) {
            (*capacity)++;
        }
        else {
            (*conflict)++;
        }
    }

    /* mark this block as accessed */
    seen_blocks[block] = 1;

    /* update the fully associative LRU cache */
    FA_time++;

    if (fa_hit != -1) {
        /* reference-cache hit: update its LRU timestamp */
        FA_CACHE[fa_hit].LRU = FA_time;
    }
    else {
        /* reference-cache miss: find a replacement frame */
        int victim = -1;

        /* prefer an invalid frame */
        for (int i = 0; i < FA_CAPACITY; i++) {
            if (!FA_CACHE[i].valid) {
                victim = i;
                break;
            }
        }

        /* if all frames are occupied, evict the LRU frame */
        if (victim == -1) {
            victim = 0;

            for (int i = 1; i < FA_CAPACITY; i++) {
                if (FA_CACHE[i].LRU < FA_CACHE[victim].LRU) {
                    victim = i;
                }
            }
        }

        FA_CACHE[victim].block = block;
        FA_CACHE[victim].LRU = FA_time;
        FA_CACHE[victim].valid = 1;
    }

    return 0;
}
