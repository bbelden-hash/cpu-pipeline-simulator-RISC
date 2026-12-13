#ifndef CACHE_H
#define CACHE_H

#include "machine_state.h"

typedef struct {
    int valid;
    int dirty;
    uint8_t tag;
    uint64_t LRU;
} CacheInfo;

typedef struct {
    uint32_t block;
    uint64_t LRU;
    int valid;
} FA_CacheLine;

extern CacheInfo CACHE[NUM_SETS][NUM_WAYS];
extern uint64_t current_time;
extern unsigned char fetch_block[BLOCK_SIZE];

int cache_hit(
    MEM_WB *mem_wb,
    EX_MEM *ex_mem,
    CacheInfo cache_entry[][NUM_WAYS],
    unsigned char L1[][NUM_WAYS][BLOCK_SIZE],
    uint8_t index,
    uint8_t tag,
    uint8_t offset
);

void block_fetch(EX_MEM *ex_mem, MEM *ram);

int evict_victim(
    int index,
    CacheInfo cache_entry[][NUM_WAYS]
);

void install_to(unsigned char L1[][NUM_WAYS][BLOCK_SIZE], 
    CacheInfo cache_entry[][NUM_WAYS], 
    int replace_way, 
    uint8_t index, 
    uint8_t tag
);

int dirty_wb(
    MEM *ram,
    CacheInfo cache_entry[][NUM_WAYS],
    unsigned char L1[][NUM_WAYS][BLOCK_SIZE],
    int replace_way,
    uint8_t index
);

int cache_miss(
    MEM_WB *mem_wb,
    EX_MEM *ex_mem,
    CacheInfo cache_entry[][NUM_WAYS],
    unsigned char L1[][NUM_WAYS][BLOCK_SIZE],
    uint8_t index,
    uint8_t offset,
    uint8_t tag
);

int classify_cache_access(
    uint32_t address, 
    int actual_hit, 
    uint64_t *compulsory, 
    uint64_t *capacity, 
    uint64_t *conflict
);

#endif