#include <stdio.h>
#include <stdlib.h>

#define MAX_PROGRAM_SIZE 100000

// relative paths to header files for architecture
#include "architectureLayer/machine_state.h"
#include "architectureLayer/initial_state.h"
#include "architectureLayer/cache.h"
#include "architectureLayer/labels/label.h"
#include "architectureLayer/branch_predictor/branch_predictors.h"

// relative path to header for program
#include "program/program.h"

// relative path to header for pipeline
#include "pipeline/pipeline.h"
#include "pipeline/utils.h"

int main(int argc, char *argv[]) {

    if (argc != 2) {
        fprintf(stderr, "error: ./<my_submission> <program.asm>\n");
        return EXIT_FAILURE;
    }

    CPU cpu;
    MEM ram;
    unsigned char L1[NUM_SETS][NUM_WAYS][BLOCK_SIZE];
    CacheInfo cache_entry[NUM_SETS][NUM_WAYS];

    MisPrediction misprediction = {0};

    initialize_machine(&cpu);
    initialize_MEM(&ram);
    flush_CACHE(L1, NUM_SETS);
    init_cache_line(cache_entry);
    
    Instrn program[MAX_PROGRAM_SIZE];
    int program_size;

    LocalLabelTable label_table = {0};
    int label_size;

    if (load_program(argv[1], program, &label_table, &program_size, &label_size) != 0) {
        fprintf(stderr, "error: failed to load a valid program\n");
        return EXIT_FAILURE;
    }

    FILE *trace = NULL;
    char *trace_file = getenv("CS630_TRACE");

    if (trace_file != NULL && trace_file[0] != '\0') {
        trace = fopen(trace_file, "w");

        if (trace == NULL) {
            perror("error opening trace file");
            return EXIT_FAILURE;
        }
    }
    
    for (int i = 0; i < program_size; i++) {
        if (program[i].op == BEQ || program[i].op == BGE || program[i].op == BLT || program[i].op == BNE || program[i].op == JUMP) {
            resolve_branch(&label_table, &program[i], program[i].label);
        }
    }

    PipelineRegisters curr = {0};
    PipelineRegisters next = {0};

    OneBit BHT_1BIT[16];
    TwoBit BHT_2BIT[16];
    
    int branches = 0;
    int taken = 0;
    int jumps = 0;
    int squash = 0;

    initialize_BHT(BHT_1BIT, BHT_2BIT);

    int clock = 0;
    int data_stalls = 0;
    int control_stalls = 0;
    int instrs = 0;

    uint8_t index = 0;
    uint8_t tag = 0;
    uint8_t offset = 0;

    int cache_stall = 0;
    int mem_stall = 0;

    int replace_way = 0;
    int dirty_block = 0;
    int eviction = 0;

    int cache_status = 2;
    int cache_hits = 0;
    int cache_misses = 0;

    uint64_t compulsory = 0;
    uint64_t capacity = 0;
    uint64_t conflict = 0;
    
    while(cpu.pc < program_size || curr.if_id.valid || curr.id_ex.valid || curr.ex_mem.valid || curr.mem_wb.valid) {
        next = (PipelineRegisters){0};

        if (writeback(&curr.mem_wb, &cpu, &instrs, trace) == -1) {
            clock++;
            break;
        }

        if (curr.ex_mem.op == LOAD || curr.ex_mem.op == LOAD_B) {
            offset = curr.ex_mem.ALU_result & 0xF;
            index = (curr.ex_mem.ALU_result >> 4) & 0x3;
            tag = (curr.ex_mem.ALU_result >> 6) & 0xF;
        } 
        else if (curr.ex_mem.op == STORE || curr.ex_mem.op == STORE_B) {
            offset = curr.ex_mem.dest & 0xF;
            index = (curr.ex_mem.dest >> 4) & 0x3;
            tag = (curr.ex_mem.dest >> 6) & 0xF;
        }

        if (cache_stall == 0) {
            cache_status = cache_hit(&next.mem_wb, &curr.ex_mem, cache_entry, L1, index, tag, offset);
            
            if (cache_status == 1 || cache_status == -1) {
    
                uint32_t address;

                if (curr.ex_mem.op == LOAD || curr.ex_mem.op == LOAD_B) {
                    address = curr.ex_mem.ALU_result;
                }
                else {
                    address = curr.ex_mem.dest;
                }

                if (classify_cache_access(address, cache_status == 1, &compulsory, &capacity, &conflict) == -1) {
                    fprintf(stderr, "error: failed to classify cache access\n");
                    return EXIT_FAILURE;
                }
            }

            if (cache_status == -1) {
                cache_stall = 1;
            }
        }

        if (cache_status == -1) {
            if (cache_stall == 1) {
                next.if_id = curr.if_id;
                next.id_ex = curr.id_ex;
                next.ex_mem = curr.ex_mem;
                next.mem_wb = (MEM_WB){0};

                replace_way = evict_victim(index, cache_entry);

                cache_stall++;
                mem_stall++;

                curr = next;
                clock++;
                continue;
            }
            else if (cache_stall == 2) {
                next.if_id = curr.if_id;
                next.id_ex = curr.id_ex;
                next.ex_mem = curr.ex_mem;
                next.mem_wb = (MEM_WB){0};

                dirty_block = dirty_wb(&ram, cache_entry, L1, replace_way, index);
                if (dirty_block == 1) {
                    eviction++;
                }

                cache_stall++;
                mem_stall++;

                curr = next;
                clock++;
                continue;
            }
            else if (cache_stall == 3) {
                next.if_id = curr.if_id;
                next.id_ex = curr.id_ex;
                next.ex_mem = curr.ex_mem;
                next.mem_wb = (MEM_WB){0};

                block_fetch(&next.ex_mem, &ram);

                cache_stall++;
                mem_stall++;

                curr = next;
                clock++;
                continue;  
            }
            else if (cache_stall == 4) {
                next.if_id = curr.if_id;
                next.id_ex = curr.id_ex;
                next.ex_mem = curr.ex_mem;
                next.mem_wb = (MEM_WB){0};

                install_to(L1, cache_entry, replace_way, index, tag);

                cache_stall++;
                mem_stall++;

                curr = next;
                clock++;
                continue; 
            } 
            else if (dirty_block == 1 && cache_stall < 9) {
                next.if_id = curr.if_id;
                next.id_ex = curr.id_ex;
                next.ex_mem = curr.ex_mem;
                next.mem_wb = (MEM_WB){0};

                cache_stall++;
                mem_stall++;

                curr = next;
                clock++;
                continue;
            } 
            else {
                if (cache_miss(&next.mem_wb, &curr.ex_mem, cache_entry, L1, index, offset, tag) == 0) {
                    fprintf(stderr, "error: failed recovery cache in cache_miss\n");
                    return EXIT_FAILURE;
                }

                dirty_block = 0;
                cache_stall = 0;
                cache_misses++;
            }
        } 
        else if (cache_status == 1) {
            cache_hits++;
        }
        else if (cache_status == 2) {
            mem(&next.mem_wb, &curr.ex_mem);
        }
        
        execute(&next.ex_mem, &curr.id_ex, &misprediction);

        if (data_hazard(&curr.if_id, &curr.id_ex, &curr.ex_mem) == 1) {
            next.if_id = curr.if_id;
            data_stalls++;
        }
        else {
            squash = 0;

            if (decode(&next.id_ex, &curr.if_id, &next.ex_mem, &curr.ex_mem, &next.mem_wb, &cpu, BHT_1BIT, BHT_2BIT, &squash, &taken) == -1) {
                next.if_id = (IF_ID){0};
                jumps++;
                control_stalls++;
            } 
            else if (squash == 1) {
                next.if_id = (IF_ID){0};
                control_stalls++;

                if (next.id_ex.cond == 1) {
                    cpu.pc = curr.if_id.instr.npc;
                } else if (next.id_ex.cond == 0) {
                    cpu.pc = curr.if_id.instr.pc + 1;
                }
            }
            else if (cpu.pc >= 0 && cpu.pc < program_size) {

                Instrn IR = program[cpu.pc];
                if (fetch(&next.if_id, &IR, &cpu.pc, BHT_1BIT, BHT_2BIT) == 1) {
                    branches++;
                    if (next.if_id.bp.BHT_2BIT == 2 || next.if_id.bp.BHT_2BIT == 3) {
                        cpu.pc = next.if_id.instr.npc;
                    }
                }
            }
        }

        curr = next;
        clock++;
    }

    if (trace != NULL) {
        fclose(trace);
    }
    
    for (int i = 0; i < NUM_REGISTERS; i++) {
        fprintf(stdout, "R%d=%d\n", i, cpu.R[i]);
    }

    if (clock != (instrs + 4 + data_stalls + control_stalls + mem_stall)) {
        fprintf(stderr, "error: upon completion of pipeline required math does not hold -> improper stall, cycle, or instr count\n");
        printf("instrs + 4 + data_stalls + ctrl_stalls + mem_stalls = %d\n", instrs + 4 + data_stalls + control_stalls + mem_stall);
        printf("cycles = %u\n", clock);
        return -1;
    }

    printf("BRANCHES=%u\n", branches);
    printf("TAKEN=%u\n", taken);
    printf("MISS_NT=%u\n", misprediction.MISS_NT);
    printf("MISS_BTFN=%u\n", misprediction.MISS_BTFN);
    printf("MISS_1BIT=%u\n", misprediction.MISS_1BIT);
    printf("MISS_2BIT=%u\n", misprediction.MISS_2BIT);
    printf("CYCLES=%u\n", clock);
    printf("INSTRS=%u\n", instrs);
    printf("DATA_STALLS=%u\n", data_stalls);
    printf("CTRL_STALLS=%u\n", control_stalls);
    printf("JUMPS=%u\n", jumps);
    printf("MEM_STALLS=%u\n", mem_stall);
    printf("ACCESSES=%u\n", cache_hits + cache_misses);
    printf("MISSES=%u\n", cache_misses);
    printf("COMPULSORY=%llu\n", compulsory);
    printf("CAPACITY=%llu\n", capacity);
    printf("CONFLICT=%llu\n", conflict);
    printf("WRITEBACKS=%u\n", eviction);

    return 0;
}