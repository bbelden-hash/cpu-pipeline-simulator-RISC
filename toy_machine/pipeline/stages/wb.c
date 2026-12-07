
#include "../pipeline.h"

int writeback(MEM_WB *mem_wb, CPU *cpu, int *instrs, FILE *trace) {

    if (mem_wb->valid == 1) {
        (*instrs)++;
    }

    if (mem_wb->valid == 0) {
        // fprintf(stdout, "bubble: +1 older istruction in EX/MEM empty\n");
        return 0;
    }

    if (mem_wb->op == HALT) {
        if (trace != NULL) {
            fprintf(trace, "PC=%d\n", mem_wb->pc);
        }
        return -1;
    }

    if (mem_wb->dest >= 0 && mem_wb->dest < NUM_REGISTERS) {
        cpu->R[mem_wb->dest] = mem_wb->reg_write;
    }

    // logic for trace
    if (trace != NULL) {

        switch (mem_wb->op) {

            case LOAD_I:
            case ADD:
            case SUB:
            case MOVE:
            case LOAD:
            case LOAD_B:
                fprintf(trace, "PC=%d R%d=%d\n",
                        mem_wb->pc,
                        mem_wb->dest,
                        (int)cpu->R[mem_wb->dest]);
                break;

            case STORE:
                fprintf(trace, "PC=%d M[%d]=%d\n",
                        mem_wb->pc,
                        mem_wb->mem_addr,
                        (int)mem_wb->mem_data);
                break;

            case STORE_B:
                fprintf(trace, "PC=%d MB[%d]=%u\n",
                        mem_wb->pc,
                        mem_wb->mem_addr,
                        (unsigned int)((uint32_t)mem_wb->mem_data & 0xFF));
                break;

            case BEQ:
            case BNE:
            case BLT:
            case BGE:
            case JUMP:
                fprintf(trace, "PC=%d\n", mem_wb->pc);
                break;

            default:
                break;
        }
    }

    return 1;
}