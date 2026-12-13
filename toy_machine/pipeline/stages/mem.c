
#include "../pipeline.h"

void mem(MEM_WB *mem_wb, EX_MEM *ex_mem) {

    if (ex_mem->valid == 0) {
        // fprintf(stdout, "bubble: +1 older instruction in EX/MEM empty\n");
        return;
    }

    mem_wb->op = ex_mem->op;
    mem_wb->pc = ex_mem->pc;
    mem_wb->reg_write = ex_mem->ALU_result;
    mem_wb->dest = ex_mem->dest;
    mem_wb->valid = 1;
}