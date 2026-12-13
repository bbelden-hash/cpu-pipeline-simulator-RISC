
#include "../architectureLayer/cache.h"
#include "../architectureLayer/machine_state.h"
#include "utils.h"
#include <stdio.h>
#include <stdlib.h>

uint64_t current_time = 0;
unsigned char fetch_block[16] = {0};

int cache_hit(MEM_WB *mem_wb, EX_MEM *ex_mem, CacheInfo cache_entry[][NUM_WAYS], unsigned char L1[][NUM_WAYS][BLOCK_SIZE], uint8_t index, uint8_t tag, uint8_t offset) {

    if (ex_mem->valid == 0) {
        return 0;
    }

    if (ex_mem->op != LOAD && ex_mem->op != LOAD_B && ex_mem->op != STORE && ex_mem->op != STORE_B) {
        return 2;
    }

    int no_hit = 0;

    for (int i = 0; i < NUM_WAYS; i++) {
        if (cache_entry[index][i].tag == tag && cache_entry[index][i].valid == 1) {

            if (ex_mem->op == LOAD) {
                uint8_t byte0 = L1[index][i][offset];
                uint8_t byte1 = L1[index][i][offset + 1];
                uint8_t byte2 = L1[index][i][offset + 2];
                uint8_t byte3 = L1[index][i][offset + 3];

                int32_t load = ((uint32_t)byte0) | ((uint32_t)byte1 << 8) | ((uint32_t)byte2 << 16) | ((uint32_t)byte3 << 24);

                current_time++;
                cache_entry[index][i].LRU = current_time;

                mem_wb->op = ex_mem->op;
                mem_wb->pc = ex_mem->pc;
                mem_wb->reg_write = load;
                mem_wb->dest = ex_mem->dest;
                mem_wb->valid = 1;
                return 1;
            }
            else if (ex_mem->op == LOAD_B) {
                uint8_t load_b = L1[index][i][offset];

                current_time++;
                cache_entry[index][i].LRU = current_time;

                mem_wb->op = ex_mem->op;
                mem_wb->pc = ex_mem->pc;
                mem_wb->reg_write = load_b;
                mem_wb->dest = ex_mem->dest;
                mem_wb->valid = 1;
                return 1;
            }
            if (ex_mem->op == STORE) {
                uint32_t storage = ex_mem->ALU_result;

                uint8_t byte0 = (storage >> 0) & 0xFF;
                uint8_t byte1 = (storage >> 8) & 0xFF;
                uint8_t byte2 = (storage >> 16) & 0xFF;
                uint8_t byte3 = (storage >> 24) & 0xFF;

                L1[index][i][offset] = byte0;
                L1[index][i][offset + 1] = byte1;
                L1[index][i][offset + 2] = byte2;
                L1[index][i][offset + 3] = byte3;

                current_time++;
                cache_entry[index][i].LRU = current_time;
                cache_entry[index][i].dirty = 1;

                mem_wb->op = ex_mem->op;
                mem_wb->pc = ex_mem->pc;
                mem_wb->valid = 1;
                mem_wb->mem_data = storage;
                mem_wb->dest = -1;
                return 1;
            }
            else if (ex_mem->op == STORE_B) {
                uint8_t storage = (ex_mem->ALU_result >> 0) & 0xFF;

                L1[index][i][offset] = storage;

                current_time++;
                cache_entry[index][i].LRU = current_time;
                cache_entry[index][i].dirty = 1;

                mem_wb->op = ex_mem->op;
                mem_wb->pc = ex_mem->pc;
                mem_wb->valid = 1;
                mem_wb->mem_data = storage;
                mem_wb->dest = -1;
                return 1;
            }
        }
        else {
            no_hit++;
        }
    }

    if (no_hit == NUM_WAYS) {
        return -1;
    }

    return 3;
}

void block_fetch(EX_MEM *ex_mem, MEM *ram) {

    int address = (ex_mem->op == LOAD || ex_mem->op == LOAD_B) ? ex_mem->ALU_result : ex_mem->dest;
    int a = (address / BLOCK_SIZE) * BLOCK_SIZE;

    if (address < 0 || address >= NUM_MEM_LOCATIONS || a + BLOCK_SIZE > NUM_MEM_LOCATIONS) {
        fprintf(stderr, "Invalid cache block address: %d\n", address);
        abort();
    }

    for (int i = 0; i < BLOCK_SIZE; i++) {
        fetch_block[i] = ram->M[wrapAddress(a + i)];
    }
}

void install_to(unsigned char L1[][NUM_WAYS][BLOCK_SIZE], CacheInfo cache_entry[][NUM_WAYS], int replace_way, uint8_t index, uint8_t tag) {

    for (int i = 0; i < BLOCK_SIZE; i++) {
        L1[index][replace_way][i] = fetch_block[i];
    }

    cache_entry[index][replace_way].tag = tag;
    cache_entry[index][replace_way].valid = 1;
    cache_entry[index][replace_way].dirty = 0;

    current_time++;
    cache_entry[index][replace_way].LRU = current_time;
}

int evict_victim(int index, CacheInfo cache_entry[][NUM_WAYS]) {

    for (int i = 0; i < NUM_WAYS; i++) {
        if (cache_entry[index][i].valid == 0) {
            return i;
        }
    }

    int replace_way = 0;
    for (int i = 1; i < NUM_WAYS; i++) {
        if (cache_entry[index][i].LRU < cache_entry[index][replace_way].LRU) {
            replace_way = i;
        }
    }

    return replace_way;
}

int dirty_wb(MEM *ram, CacheInfo cache_entry[][NUM_WAYS], unsigned char L1[][NUM_WAYS][BLOCK_SIZE], int replace_way, uint8_t index) {

    int old_address = (cache_entry[index][replace_way].tag << 6) | (index << 4);
    if (cache_entry[index][replace_way].valid && cache_entry[index][replace_way].dirty) {

        for (int i = 0; i < BLOCK_SIZE; i++) {
            ram->M[wrapAddress(old_address + i)] = L1[index][replace_way][i];
        }
        return 1;
    }

    return 0;
}


int cache_miss(MEM_WB *mem_wb, EX_MEM *ex_mem, CacheInfo cache_entry[][NUM_WAYS], unsigned char L1[][NUM_WAYS][BLOCK_SIZE], uint8_t index, uint8_t offset, uint8_t tag) {

    if (ex_mem->valid == 0) {
        return 0;
    }

    int done = 0;

    for (int i = 0; i < NUM_WAYS; i++) {
        if (cache_entry[index][i].tag == tag && cache_entry[index][i].valid == 1) {

            if (ex_mem->op == LOAD) {
                uint8_t byte0 = L1[index][i][offset];
                uint8_t byte1 = L1[index][i][offset + 1];
                uint8_t byte2 = L1[index][i][offset + 2];
                uint8_t byte3 = L1[index][i][offset + 3];

                int32_t load = ((uint32_t)byte0) | ((uint32_t)byte1 << 8) | ((uint32_t)byte2 << 16) | ((uint32_t)byte3 << 24);

                current_time++;

                cache_entry[index][i].LRU = current_time;
                cache_entry[index][i].valid = 1;
                cache_entry[index][i].dirty = 0;

                mem_wb->op = ex_mem->op;
                mem_wb->pc = ex_mem->pc;
                mem_wb->reg_write = load;
                mem_wb->dest = ex_mem->dest;
                mem_wb->valid = 1;
                done = 1;
            }
            else if (ex_mem->op == LOAD_B) {
                uint8_t load_b = L1[index][i][offset];

                current_time++;

                cache_entry[index][i].LRU = current_time;
                cache_entry[index][i].valid = 1;
                cache_entry[index][i].dirty = 0;

                mem_wb->op = ex_mem->op;
                mem_wb->pc = ex_mem->pc;
                mem_wb->reg_write = load_b;
                mem_wb->dest = ex_mem->dest;
                mem_wb->valid = 1;
                done = 1;
            }
            else if (ex_mem->op == STORE) {
                uint32_t storage = ex_mem->ALU_result;

                uint8_t byte0 = (storage >> 0) & 0xFF;
                uint8_t byte1 = (storage >> 8) & 0xFF;
                uint8_t byte2 = (storage >> 16) & 0xFF;
                uint8_t byte3 = (storage >> 24) & 0xFF;

                L1[index][i][offset] = byte0;
                L1[index][i][offset + 1] = byte1;
                L1[index][i][offset + 2] = byte2;
                L1[index][i][offset + 3] = byte3;

                current_time++;
                
                cache_entry[index][i].LRU = current_time;
                cache_entry[index][i].dirty = 1;
                cache_entry[index][i].valid = 1;

                mem_wb->op = ex_mem->op;
                mem_wb->pc = ex_mem->pc;
                mem_wb->valid = 1;
                mem_wb->mem_data = storage;
                mem_wb->dest = -1;
                done = 1;
            }
            else if (ex_mem->op == STORE_B) {
                uint8_t storage = (ex_mem->ALU_result >> 0) & 0xFF;

                L1[index][i][offset] = storage;

                current_time++;
                
                cache_entry[index][i].LRU = current_time;
                cache_entry[index][i].dirty = 1;
                cache_entry[index][i].valid = 1;

                mem_wb->op = ex_mem->op;
                mem_wb->pc = ex_mem->pc;
                mem_wb->valid = 1;
                mem_wb->mem_data = storage;
                mem_wb->dest = -1;
                done = 1;
            }
        }
    }

    if (done == 1) {
        return 1;
    } 
    else {
        return 0;
    }
}


