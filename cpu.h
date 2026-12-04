/* cpu.h
 * Machine = CPU + Bus + RAM, kept as separate parts to match the diagram.
 *   CPU : GPRs R0-R3, SPRs (PC, IR, MAR, MDR, Z), ALU, control unit, clock
 *   Bus : address bus, data bus, control line (READ / WRITE)
 *   RAM : 64 x 16-bit words, reached only through the bus
 * Instruction word: [opcode:4][rd:2][rs:2][imm/addr:8]
 * One clock tick per stage: FETCH, DECODE, EXECUTE.
 */

#ifndef CPU_H
#define CPU_H

#define RAM_WORDS 64
#define NREGS     4
#define MAX_STEPS 500

typedef unsigned short u16;

#define OP_HALT  0x0 /* HALT                  */
#define OP_LOADI 0x1 /* LOADI rd, imm8        */
#define OP_LOAD  0x2 /* LOAD  rd, [addr]      */
#define OP_STORE 0x3 /* STORE rd, [addr]      */
#define OP_ADD   0x4 /* ADD   rd, rs          */
#define OP_SUB   0x5 /* SUB   rd, rs          */
#define OP_MUL   0x6 /* MUL   rd, rs          */
#define OP_ADDI  0x7 /* ADDI  rd, imm8        */
#define OP_MOV   0x8 /* MOV   rd, rs          */
#define OP_CMP   0x9 /* CMP   rd, rs          */
#define OP_JMP   0xA /* JMP   addr            */
#define OP_JZ    0xB /* JZ    addr            */
#define OP_JNZ   0xC /* JNZ   addr            */
#define OP_CALL  0xD /* CALL  addr            */
#define OP_RET   0xE /* RET                   */
#define OP_STACK 0xF /* PUSH/POP rd (rs=0/1)  */

#define KIND_EMPTY 0
#define KIND_CODE  1
#define KIND_DATA  2

#define FAULT_NONE 0
#define FAULT_PC   1
#define FAULT_OP   2
#define FAULT_ADDR 3

/* Control-unit stage that the next clock tick will perform. */
#define STAGE_FETCH   0
#define STAGE_DECODE  1
#define STAGE_EXECUTE 2

/* Bus control line. */
#define BUS_IDLE  0
#define BUS_READ  1
#define BUS_WRITE 2

/* ALU operations. PASS sends B straight through (used by LOADI/LOAD/MOV). */
#define ALU_NONE 0
#define ALU_PASS 1
#define ALU_ADD  2
#define ALU_SUB  3
#define ALU_MUL  4

typedef struct {
    u16 cell[RAM_WORDS];
} Ram;

typedef struct {
    u16 addr;  /* address bus: driven from MAR */
    u16 data;  /* data bus: to / from MDR      */
    int ctrl;  /* BUS_IDLE, BUS_READ, BUS_WRITE */
} Bus;

typedef struct {
    int op;    /* ALU_* used this instruction, ALU_NONE if unused */
    u16 a;     /* input A */
    u16 b;     /* input B */
    u16 out;   /* result  */
    int z;     /* out == 0 */
} Alu;

typedef struct {
    int stage; /* STAGE_* the next tick runs */
    u16 op;    /* decoded fields, filled by DECODE */
    u16 rd;
    u16 rs;
    u16 imm;
} ControlUnit;

typedef struct {
    u16 r[NREGS]; /* GPR */
    u16 pc;       /* SPR: address of next instruction */
    u16 ir;       /* SPR: instruction register        */
    u16 mar;      /* SPR: memory address register     */
    u16 mdr;      /* SPR: memory data register        */
    u16 sp;       /* SPR: stack pointer               */
    int z;        /* SPR: zero flag                   */
    Alu alu;
    ControlUnit cu;
    unsigned long clock; /* ticks so far */
    int halted;
} Cpu;

typedef struct {
    Cpu cpu;
    Bus bus;
    Ram ram;
} Machine;

/* What happened during one instruction, for the trace. */
typedef struct {
    int ran;            /* 1 if an instruction was fetched */
    int halted;         /* 1 if this instruction was HALT  */
    int fault;          /* FAULT_* */
    unsigned long clk;  /* clock tick of the FETCH stage */
    u16 fetch_pc;       /* PC used by FETCH */
    u16 ir;             /* word fetched */
    int mem;            /* BUS_READ / BUS_WRITE during EXECUTE, else BUS_IDLE */
    u16 mem_addr;
    u16 mem_data;
    int wb_reg;         /* register written in EXECUTE, -1 for none */
    u16 wb_val;
    int jump;           /* 0 = not a jump, 1 = taken, 2 = not taken */
    u16 jump_to;
    int stack;
    u16 stack_addr;
    u16 stack_data;
} StepResult;

/* Zero the CPU, bus, and RAM. */
void machine_clear(Machine *m);

/* Clear the machine, then place 64 words into RAM (the manual load). */
void machine_load(Machine *m, const u16 *words);

/* Bus transactions. These are the only way the CPU touches RAM. */
u16 bus_read(Machine *m, u16 addr);
void bus_write(Machine *m, u16 addr, u16 data);

/* One clock tick: run the current stage (FETCH, DECODE, or EXECUTE).
 * Returns 1 to keep running, 0 when halted or faulted.
 */
int cpu_tick(Machine *m, StepResult *step);

/* Three ticks: one full fetch-decode-execute cycle.
 * Returns 1 to keep running, 0 when halted or faulted.
 */
int cpu_step(Machine *m, StepResult *step);

#endif
