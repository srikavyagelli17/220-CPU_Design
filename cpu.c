/* cpu.c
 * Clock-driven CPU. Each cpu_tick() runs one stage:
 *   FETCH   : MAR <- PC, bus READ, MDR <- RAM[MAR], IR <- MDR, PC <- PC + 1
 *   DECODE  : control unit splits IR into opcode, rd, rs, imm
 *   EXECUTE : ALU and/or bus work, register write-back, PC change on jumps
 * Arithmetic is 16-bit and wraps. LOADI/ADDI immediates are sign-extended.
 */

#include "cpu.h"

/* Sign-extend an 8-bit immediate to 16 bits. */
static u16 sx8(u16 imm)
{
    imm = (u16)(imm & 0xFFu);
    if (imm & 0x80u) {
        return (u16)(imm | 0xFF00u);
    }
    return imm;
}

/* Reject addresses outside the 32-word RAM. */
static int bad_addr(u16 addr)
{
    return addr >= RAM_WORDS;
}

void machine_clear(Machine *m)
{
    int i;

    for (i = 0; i < NREGS; i++) {
        m->cpu.r[i] = 0;
    }
    m->cpu.pc = 0;
    m->cpu.ir = 0;
    m->cpu.mar = 0;
    m->cpu.mdr = 0;
    m->cpu.sp = RAM_WORDS;
    m->cpu.z = 0;
    m->cpu.alu.op = ALU_NONE;
    m->cpu.alu.a = 0;
    m->cpu.alu.b = 0;
    m->cpu.alu.out = 0;
    m->cpu.alu.z = 0;
    m->cpu.cu.stage = STAGE_FETCH;
    m->cpu.cu.op = 0;
    m->cpu.cu.rd = 0;
    m->cpu.cu.rs = 0;
    m->cpu.cu.imm = 0;
    m->cpu.clock = 0;
    m->cpu.halted = 0;

    m->bus.addr = 0;
    m->bus.data = 0;
    m->bus.ctrl = BUS_IDLE;

    for (i = 0; i < RAM_WORDS; i++) {
        m->ram.cell[i] = 0;
    }
}

void machine_load(Machine *m, const u16 *words)
{
    int i;

    machine_clear(m);
    for (i = 0; i < RAM_WORDS; i++) {
        m->ram.cell[i] = words[i];
    }
}

u16 bus_read(Machine *m, u16 addr)
{
    m->bus.addr = addr;
    m->bus.ctrl = BUS_READ;
    m->bus.data = m->ram.cell[addr];
    return m->bus.data;
}

void bus_write(Machine *m, u16 addr, u16 data)
{
    m->bus.addr = addr;
    m->bus.ctrl = BUS_WRITE;
    m->bus.data = data;
    m->ram.cell[addr] = data;
}

/* Run one ALU operation. Records inputs and output so the trace can show them. */
static u16 alu_run(Cpu *cpu, int op, u16 a, u16 b)
{
    u16 out;

    switch (op) {
    case ALU_ADD:
        out = (u16)(a + b);
        break;
    case ALU_SUB:
        out = (u16)(a - b);
        break;
    case ALU_MUL: /* low 16 bits; multiply as unsigned to avoid int overflow */
        out = (u16)((unsigned)a * (unsigned)b);
        break;
    default: /* ALU_PASS */
        out = b;
        break;
    }
    cpu->alu.op = op;
    cpu->alu.a = a;
    cpu->alu.b = b;
    cpu->alu.out = out;
    cpu->alu.z = (out == 0);
    return out;
}

static int fault(Machine *m, StepResult *step, int code)
{
    step->fault = code;
    m->cpu.halted = 1;
    return 0;
}

static int stage_fetch(Machine *m, StepResult *step)
{
    Cpu *cpu = &m->cpu;

    step->ran = 0;
    step->halted = 0;
    step->fault = FAULT_NONE;
    step->clk = cpu->clock;
    step->fetch_pc = cpu->pc;
    step->ir = cpu->ir;
    step->mem = BUS_IDLE;
    step->mem_addr = 0;
    step->mem_data = 0;
    step->wb_reg = -1;
    step->wb_val = 0;
    step->jump = 0;
    step->jump_to = 0;
    step->stack = 0;
    step->stack_addr = 0;
    step->stack_data = 0;

    if (bad_addr(cpu->pc)) {
        return fault(m, step, FAULT_PC);
    }

    cpu->alu.op = ALU_NONE;          /* new instruction: ALU not used yet */
    cpu->mar = cpu->pc;              /* MAR <- PC          */
    cpu->mdr = bus_read(m, cpu->mar); /* MDR <- RAM[MAR]    */
    cpu->ir = cpu->mdr;              /* IR  <- MDR         */
    cpu->pc = (u16)(cpu->pc + 1);    /* PC  <- PC + 1      */

    step->ran = 1;
    step->ir = cpu->ir;
    cpu->cu.stage = STAGE_DECODE;
    return 1;
}

static int stage_decode(Machine *m, StepResult *step)
{
    Cpu *cpu = &m->cpu;

    cpu->cu.op = (u16)((cpu->ir >> 12) & 0xFu);
    cpu->cu.rd = (u16)((cpu->ir >> 10) & 0x3u);
    cpu->cu.rs = (u16)((cpu->ir >> 8) & 0x3u);
    cpu->cu.imm = (u16)(cpu->ir & 0xFFu);
    cpu->cu.stage = STAGE_EXECUTE;

    if (cpu->cu.op > OP_STACK) {
        return fault(m, step, FAULT_OP);
    }
    return 1;
}

/* Write an ALU result to rd and copy the ALU zero output into Z. */
static void write_back(Cpu *cpu, StepResult *step, u16 rd, u16 v)
{
    cpu->r[rd] = v;
    cpu->z = cpu->alu.z;
    step->wb_reg = (int)rd;
    step->wb_val = v;
}

static int branch(Machine *m, StepResult *step, int take)
{
    u16 target = m->cpu.cu.imm;

    step->jump_to = target;
    if (!take) {
        step->jump = 2;
        return 1;
    }
    if (bad_addr(target)) {
        return fault(m, step, FAULT_ADDR);
    }
    m->cpu.pc = target;
    step->jump = 1;
    return 1;
}

static int stage_execute(Machine *m, StepResult *step)
{
    Cpu *cpu = &m->cpu;
    u16 rd = cpu->cu.rd;
    u16 rs = cpu->cu.rs;
    u16 imm = cpu->cu.imm;

    cpu->cu.stage = STAGE_FETCH;

    switch (cpu->cu.op) {
    case OP_HALT:
        cpu->halted = 1;
        step->halted = 1;
        return 0;

    case OP_LOADI: /* rd = sign_extend(imm) */
        write_back(cpu, step, rd, alu_run(cpu, ALU_PASS, 0, sx8(imm)));
        return 1;

    case OP_LOAD: /* MAR <- addr, bus READ, MDR <- RAM[MAR], rd <- MDR */
        if (bad_addr(imm)) {
            return fault(m, step, FAULT_ADDR);
        }
        cpu->mar = imm;
        cpu->mdr = bus_read(m, cpu->mar);
        step->mem = BUS_READ;
        step->mem_addr = cpu->mar;
        step->mem_data = cpu->mdr;
        write_back(cpu, step, rd, alu_run(cpu, ALU_PASS, 0, cpu->mdr));
        return 1;

    case OP_STORE: /* MAR <- addr, MDR <- rd, bus WRITE */
        if (bad_addr(imm)) {
            return fault(m, step, FAULT_ADDR);
        }
        cpu->mar = imm;
        cpu->mdr = cpu->r[rd];
        bus_write(m, cpu->mar, cpu->mdr);
        step->mem = BUS_WRITE;
        step->mem_addr = cpu->mar;
        step->mem_data = cpu->mdr;
        return 1;

    case OP_ADD:
        write_back(cpu, step, rd, alu_run(cpu, ALU_ADD, cpu->r[rd], cpu->r[rs]));
        return 1;

    case OP_SUB:
        write_back(cpu, step, rd, alu_run(cpu, ALU_SUB, cpu->r[rd], cpu->r[rs]));
        return 1;

    case OP_MUL:
        write_back(cpu, step, rd, alu_run(cpu, ALU_MUL, cpu->r[rd], cpu->r[rs]));
        return 1;

    case OP_ADDI:
        write_back(cpu, step, rd, alu_run(cpu, ALU_ADD, cpu->r[rd], sx8(imm)));
        return 1;

    case OP_MOV:
        write_back(cpu, step, rd, alu_run(cpu, ALU_PASS, 0, cpu->r[rs]));
        return 1;

    case OP_CMP: /* ALU subtracts; only Z is kept, no register write */
        alu_run(cpu, ALU_SUB, cpu->r[rd], cpu->r[rs]);
        cpu->z = cpu->alu.z;
        return 1;

    case OP_JMP:
        return branch(m, step, 1);

    case OP_CALL:
        if (bad_addr(imm) || cpu->sp <= 48) {
            return fault(m, step, FAULT_ADDR);
        }
        cpu->sp--;
        cpu->mar = cpu->sp;
        cpu->mdr = cpu->pc;
        bus_write(m, cpu->mar, cpu->mdr);
        cpu->pc = imm;
        step->mem = BUS_WRITE;
        step->mem_addr = cpu->mar;
        step->mem_data = cpu->mdr;
        step->stack = 1;
        step->stack_addr = cpu->mar;
        step->stack_data = cpu->mdr;
        step->jump = 1;
        step->jump_to = cpu->pc;
        return 1;

    case OP_JZ:
        return branch(m, step, cpu->z);

    case OP_JNZ:
        return branch(m, step, !cpu->z);

    case OP_STACK:
        if (rs == 1) {
            if (cpu->sp >= RAM_WORDS) {
                return fault(m, step, FAULT_ADDR);
            }
            cpu->mar = cpu->sp;
            cpu->mdr = bus_read(m, cpu->mar);
            cpu->sp++;
            step->mem = BUS_READ;
            step->mem_addr = cpu->mar;
            step->mem_data = cpu->mdr;
            step->stack = 1;
            step->stack_addr = cpu->mar;
            step->stack_data = cpu->mdr;
            write_back(cpu, step, rd, alu_run(cpu, ALU_PASS, 0, cpu->mdr));
            return 1;
        }
        if (cpu->sp <= 48) {
            return fault(m, step, FAULT_ADDR);
        }
        cpu->sp--;
        cpu->mar = cpu->sp;
        cpu->mdr = cpu->r[rd];
        bus_write(m, cpu->mar, cpu->mdr);
        step->mem = BUS_WRITE;
        step->mem_addr = cpu->mar;
        step->mem_data = cpu->mdr;
        step->stack = 1;
        step->stack_addr = cpu->mar;
        step->stack_data = cpu->mdr;
        return 1;

    case OP_RET:
        if (cpu->sp >= RAM_WORDS) {
            return fault(m, step, FAULT_ADDR);
        }
        cpu->mar = cpu->sp;
        cpu->mdr = bus_read(m, cpu->mar);
        cpu->sp++;
        cpu->pc = cpu->mdr;
        step->mem = BUS_READ;
        step->mem_addr = cpu->mar;
        step->mem_data = cpu->mdr;
        step->stack = 1;
        step->stack_addr = cpu->mar;
        step->stack_data = cpu->mdr;
        step->jump = 1;
        step->jump_to = cpu->pc;
        return 1;

    default:
        return fault(m, step, FAULT_OP);
    }
}

int cpu_tick(Machine *m, StepResult *step)
{
    Cpu *cpu = &m->cpu;

    if (cpu->halted) {
        return 0;
    }
    cpu->clock++;
    switch (cpu->cu.stage) {
    case STAGE_FETCH:
        return stage_fetch(m, step);
    case STAGE_DECODE:
        return stage_decode(m, step);
    default:
        return stage_execute(m, step);
    }
}

int cpu_step(Machine *m, StepResult *step)
{
    step->ran = 0;
    step->halted = 0;
    step->fault = FAULT_NONE;

    if (m->cpu.halted) {
        step->halted = 1;
        return 0;
    }
    do {
        if (!cpu_tick(m, step)) {
            return 0;
        }
    } while (m->cpu.cu.stage != STAGE_FETCH);
    return 1;
}
