#include <stdio.h>
#include <stdlib.h>

#define MAX_PROGRAM_SIZE 100000

// relative paths to header files for architecture
#include "architectureLayer/machine_state.h"
#include "architectureLayer/initial_state.h"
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
    MisPrediction misprediction = {0};

    initialize_machine(&cpu);
    initialize_MEM(&ram);
    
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
    
    while(cpu.pc < program_size || curr.if_id.valid || curr.id_ex.valid || curr.ex_mem.valid || curr.mem_wb.valid) {
        next = (PipelineRegisters){0};

        if (writeback(&curr.mem_wb, &cpu, &instrs, trace) == -1) {
            clock++;
            break;
        }

        mem(&next.mem_wb, &curr.ex_mem, &ram);
        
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

    if (clock != (instrs + 4 + data_stalls + control_stalls)) {
        fprintf(stderr, "error: upon completion of pipeline required math does not hold -> improper stall, cycle, or instr count\n");
        printf("instrs + 4 + data_stalls + ctrl_stalls = %d\n", instrs + 4 + data_stalls + control_stalls);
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

    return 0;
}