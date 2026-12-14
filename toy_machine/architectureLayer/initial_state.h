#ifndef INITIAL_STATE_H
#define INITIAL_STATE_H

#include "machine_state.h"
#include "cache.h"

// initializes all registers R0-R7, the program counter (PC) to 0 from the CPU struct
void initialize_machine(CPU *cpu) {
    *cpu = (CPU){0};
}

// initializes all locations in the 'ram' array to 0 from the MEM struct
void initialize_MEM(MEM *ram) {
    *ram = (MEM){0};
}

// flushes the cache by resetting to {0}
void flush_CACHE(unsigned char L1[][NUM_WAYS][BLOCK_SIZE], int sets) {
    for (int i = 0; i < sets; i++) {
        for (int j = 0; j < NUM_WAYS; j++) {
            for (int k = 0; k < BLOCK_SIZE; k++) {
                L1[i][j][k] = 0;
            }
        }
    }
}

void init_cache_line(CacheInfo cache_entry[][NUM_WAYS]) {
    for (int i = 0; i < NUM_SETS; i++) {
        for (int j = 0; j < NUM_WAYS; j++) {
            cache_entry[i][j] = (CacheInfo){0};
        }
    }
}

// cpu is a pointer variable that stores a memory address to a 'CPU' struct
// ram is a pointer variable that stores a memory address to a 'MEM' struct

#endif