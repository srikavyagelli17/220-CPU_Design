/* display.c
 * All printing: ISA table, listings, registers, and the 64-word RAM dump.
 * ASCII is the high byte then the low byte. '.' stands for non-printable.
 */

#include "display.h"

#include <stdio.h>

/* String builder helpers: the project uses no C library besides printf. */
/* Length of a NUL-terminated string. */
static int bslen(const char *s)
{
    int n = 0;
    while (s[n] != 0) {
        n++;
    }
    return n;
}

/* Append string s to buffer b (capacity cap), always NUL-terminated. */
static void bapp(char *b, int cap, const char *s)
{
    int n = bslen(b);
    int i = 0;

    while (s[i] != 0 && n < cap - 1) {
        b[n] = s[i];
        n++;
        i++;
    }
    b[n] = 0;
}

/* Append one character. */
static void bapp_ch(char *b, int cap, char c)
{
    int n = bslen(b);
    if (n < cap - 1) {
        b[n] = c;
        b[n + 1] = 0;
    }
}

/* Append a signed decimal number. */
static void bapp_dec(char *b, int cap, int v)
{
    char tmp[16];
    int i = 0;
    int neg = 0;

    if (v < 0) {
        neg = 1;
        v = -v;
    }
    if (v == 0) {
        tmp[i] = '0';
        i++;
    }
    while (v > 0 && i < (int)sizeof tmp) {
        tmp[i] = (char)('0' + (v % 10));
        i++;
        v /= 10;
    }
    if (neg) {
        bapp_ch(b, cap, '-');
    }
    while (i > 0) {
        i--;
        bapp_ch(b, cap, tmp[i]);
    }
}

/* Append a byte as 0xNN. */
static void bapp_hex2(char *b, int cap, unsigned v)
{
    const char *hex = "0123456789ABCDEF";
    bapp(b, cap, "0x");
    bapp_ch(b, cap, hex[(v >> 4) & 0xFu]);
    bapp_ch(b, cap, hex[v & 0xFu]);
}

/* Printable ASCII character, or '.' if not printable. */
static char glyph(int c)
{
    if (c >= 32 && c <= 126) {
        return (char)c;
    }
    return '.';
}

/* Print the low nbits of v in binary, most significant bit first. */
static void print_bits(unsigned v, int nbits)
{
    int i;
    for (i = nbits - 1; i >= 0; i--) {
        printf("%c", (v & (1u << i)) ? '1' : '0');
    }
}

/* opcode rd rs imm, as in: 0110 01 10 00000000 */
static void print_fields(u16 w)
{
    print_bits((unsigned)((w >> 12) & 0xFu), 4);
    printf(" ");
    print_bits((unsigned)((w >> 10) & 0x3u), 2);
    printf(" ");
    print_bits((unsigned)((w >> 8) & 0x3u), 2);
    printf(" ");
    print_bits((unsigned)(w & 0xFFu), 8);
}

/* 16 bits in groups of four: 0000 0000 0100 0000 */
static void print_nibbles(u16 w)
{
    print_bits((unsigned)((w >> 12) & 0xFu), 4);
    printf(" ");
    print_bits((unsigned)((w >> 8) & 0xFu), 4);
    printf(" ");
    print_bits((unsigned)((w >> 4) & 0xFu), 4);
    printf(" ");
    print_bits((unsigned)(w & 0xFu), 4);
}

/* Sign-extend the 8-bit immediate (e.g. 0xFF -> -1). */
static int sex_disp(unsigned imm)
{
    imm &= 0xFFu;
    if (imm & 0x80u) {
        return (int)imm - 256;
    }
    return (int)imm;
}

/* Append a register name R0-R3. */
static void bapp_reg(char *b, int cap, unsigned reg)
{
    bapp(b, cap, "R");
    bapp_ch(b, cap, (char)('0' + (reg & 3u)));
}

/* Label name if this address has one, otherwise a 2-digit hex address. */
static void bapp_target(char *b, int cap, const Image *img, unsigned addr)
{
    const char *lab = label_at(img, (u16)addr);
    if (lab != 0) {
        bapp(b, cap, lab);
    } else {
        bapp_hex2(b, cap, addr);
    }
}

/* Append a two-register instruction, e.g. "MUL R0, R1". */
static void bapp_rr(char *b, int cap, const char *op, unsigned rd, unsigned rs)
{
    bapp(b, cap, op);
    bapp(b, cap, " ");
    bapp_reg(b, cap, rd);
    bapp(b, cap, ", ");
    bapp_reg(b, cap, rs);
}

/* Disassemble one instruction word into out. */
static void disasm(u16 w, const Image *img, char *out, int cap)
{
    unsigned op = (unsigned)((w >> 12) & 0xFu);
    unsigned rd = (unsigned)((w >> 10) & 0x3u);
    unsigned rs = (unsigned)((w >> 8) & 0x3u);
    unsigned imm = (unsigned)(w & 0xFFu);

    out[0] = 0;
    switch (op) {
    case OP_HALT:
        bapp(out, cap, "HALT");
        break;
    case OP_LOADI:
        bapp(out, cap, "LOADI ");
        bapp_reg(out, cap, rd);
        bapp(out, cap, ", ");
        bapp_dec(out, cap, sex_disp(imm));
        break;
    case OP_LOAD:
        bapp(out, cap, "LOAD ");
        bapp_reg(out, cap, rd);
        bapp(out, cap, ", [");
        bapp_target(out, cap, img, imm);
        bapp(out, cap, "]");
        break;
    case OP_STORE:
        bapp(out, cap, "STORE ");
        bapp_reg(out, cap, rd);
        bapp(out, cap, ", [");
        bapp_target(out, cap, img, imm);
        bapp(out, cap, "]");
        break;
    case OP_ADD:
        bapp_rr(out, cap, "ADD", rd, rs);
        break;
    case OP_SUB:
        bapp_rr(out, cap, "SUB", rd, rs);
        break;
    case OP_MUL:
        bapp_rr(out, cap, "MUL", rd, rs);
        break;
    case OP_ADDI:
        bapp(out, cap, "ADDI ");
        bapp_reg(out, cap, rd);
        bapp(out, cap, ", ");
        bapp_dec(out, cap, sex_disp(imm));
        break;
    case OP_MOV:
        bapp_rr(out, cap, "MOV", rd, rs);
        break;
    case OP_CMP:
        bapp_rr(out, cap, "CMP", rd, rs);
        break;
    case OP_JMP:
        bapp(out, cap, "JMP ");
        bapp_target(out, cap, img, imm);
        break;
    case OP_JZ:
        bapp(out, cap, "JZ ");
        bapp_target(out, cap, img, imm);
        break;
    case OP_JNZ:
        bapp(out, cap, "JNZ ");
        bapp_target(out, cap, img, imm);
        break;
    case OP_CALL:
        bapp(out, cap, "CALL ");
        bapp_target(out, cap, img, imm);
        break;
    case OP_RET:
        bapp(out, cap, "RET");
        break;
    case OP_STACK:
        bapp(out, cap, rs == 1 ? "POP " : "PUSH ");
        bapp_reg(out, cap, rd);
        break;
    default:
        bapp(out, cap, "???");
        break;
    }
}

/* Code is disassembled. Data shows DATA and its label. Empty shows --. */
static void decode_cell(const Image *img, u16 addr, char *out, int cap)
{
    const char *lab = label_at(img, addr);
    char inst[64];

    out[0] = 0;
    if (img->kind[addr] == KIND_DATA) {
        bapp(out, cap, "DATA");
        if (lab != 0) {
            bapp(out, cap, " ");
            bapp(out, cap, lab);
        }
        return;
    }
    if (img->kind[addr] == KIND_CODE) {
        if (lab != 0) {
            bapp(out, cap, lab);
            bapp(out, cap, ": ");
        }
        disasm(img->ram[addr], img, inst, 64);
        bapp(out, cap, inst);
        return;
    }
    if (lab != 0) {
        bapp(out, cap, lab);
        return;
    }
    bapp(out, cap, "--");
}

/* Readable text for a CPU fault code. */
static const char *fault_text(int fault)
{
    if (fault == FAULT_PC) {
        return "PC out of range";
    }
    if (fault == FAULT_OP) {
        return "unknown opcode";
    }
    if (fault == FAULT_ADDR) {
        return "address out of range";
    }
    return "unknown fault";
}

/* Mnemonic for a 4-bit opcode. */
static const char *op_name(unsigned op)
{
    static const char *names[] = {
        "HALT", "LOADI", "LOAD", "STORE", "ADD", "SUB", "MUL", "ADDI",
        "MOV", "CMP", "JMP", "JZ", "JNZ", "CALL", "RET", "STACK"
    };
    if (op <= OP_STACK) {
        return names[op];
    }
    return "???";
}

/* Name of the ALU operation used this step. */
static const char *alu_name(int op)
{
    switch (op) {
    case ALU_PASS: return "PASS";
    case ALU_ADD:  return "ADD";
    case ALU_SUB:  return "SUB";
    case ALU_MUL:  return "MUL";
    default:       return "--";
    }
}

/* Name of the bus control signal. */
static const char *bus_name(int ctrl)
{
    if (ctrl == BUS_READ) {
        return "READ";
    }
    if (ctrl == BUS_WRITE) {
        return "WRITE";
    }
    return "IDLE";
}

/* '*' marks a value that changed this step. */
static char chg(int changed)
{
    return changed ? '*' : ' ';
}

/* Machine summary and instruction encoding table (printed once). */
void display_isa(void)
{
    printf("CPU SIMULATOR\n");
    printf("MACHINE  CPU <-> BUS <-> RAM\n");
    printf("  CPU    GPR R0-R3 | SPR PC IR MAR MDR SP Z | ALU | control unit | clock\n");
    printf("  BUS    address (from MAR) | data (to/from MDR) | control READ/WRITE\n");
    printf("  RAM    64 words x 16 bits, 0x00-0x3F\n");
    printf("WORD     16-bit [opcode:4][rd:2][rs:2][imm/addr:8], imm signed 8-bit\n");
    printf("CLOCK    1 tick per stage: FETCH, DECODE, EXECUTE (3 ticks/instruction)\n");
    printf("\n");
    printf("OPCODE  MNEMONIC  FORMAT              MEANING\n");
    printf("0000    HALT      HALT                stop execution\n");
    printf("0001    LOADI     LOADI rd, imm8      rd = sign_extend(imm8); set Z\n");
    printf("0010    LOAD      LOAD rd, [addr]     rd = RAM[addr]; set Z\n");
    printf("0011    STORE     STORE rd, [addr]    RAM[addr] = rd\n");
    printf("0100    ADD       ADD rd, rs          rd = rd + rs; set Z\n");
    printf("0101    SUB       SUB rd, rs          rd = rd - rs; set Z\n");
    printf("0110    MUL       MUL rd, rs          rd = low16(rd * rs); set Z\n");
    printf("0111    ADDI      ADDI rd, imm8       rd = rd + sign_extend(imm8); set Z\n");
    printf("1000    MOV       MOV rd, rs          rd = rs; set Z\n");
    printf("1001    CMP       CMP rd, rs          Z = (rd - rs == 0); no register write\n");
    printf("1010    JMP       JMP addr            PC = addr\n");
    printf("1011    JZ        JZ addr             if Z then PC = addr\n");
    printf("1100    JNZ       JNZ addr            if Z is clear then PC = addr\n");
    printf("1101    CALL      CALL addr           push return PC; PC = addr\n");
    printf("1110    RET       RET                 PC = pop()\n");
    printf("1111    PUSH      PUSH rd   (rs=00)   SP = SP - 1; RAM[SP] = rd\n");
    printf("1111    POP       POP rd    (rs=01)   rd = RAM[SP]; SP = SP + 1\n");
    printf("\n");
    printf("KEY\n");
    printf("* = changed this step (register or RAM word)\n");
    printf("> = instruction executed this step\n");
    printf("ASCII = high byte, low byte; '.' = non-printable\n");
    printf("<- = register transfer; STEP header PC = executed, SPR PC = next fetch\n");
    printf("\n");
}

/* Print a heading and an indented listing (C source or assembly). */
void display_listing(const char *heading, const char **lines)
{
    int i;

    printf("%s\n", heading);
    if (lines == 0) {
        printf("\n");
        return;
    }
    for (i = 0; lines[i] != 0; i++) {
        printf("    %s\n", lines[i]);
    }
    printf("\n");
}

/* Hand translation table: address, assembly, binary fields, hex.
 * Also reports whether the hand encoding matches the assembler. */
void display_hand(const Image *img, const u16 *hand, int matches)
{
    int i;
    char text[80];

    printf("Hand translation (these words are loaded into RAM manually):\n");
    printf("    ADDR | ASSEMBLY                | OPCODE RD RS IMM/ADDR  | HEX\n");
    for (i = 0; i < RAM_WORDS; i++) {
        u16 w = hand[i];
        const char *lab = label_at(img, (u16)i);

        if (img->kind[i] == KIND_CODE) {
            disasm(w, img, text, 80);
            printf("    0x%02X | %-23s | ", i, text);
            print_fields(w);
            printf("    | 0x%04X\n", (unsigned)w);
        } else if (img->kind[i] == KIND_DATA) {
            printf("    0x%02X | DATA %-18s | ", i, lab != 0 ? lab : "");
            print_nibbles(w);
            printf("    | 0x%04X = %u\n", (unsigned)w, (unsigned)w);
        }
    }
    printf("    Check against assembler output: %s\n\n",
           matches ? "MATCH (every RAM word)" : "MISMATCH");
}

/* EXECUTE stage description, built from the decoded fields and the ALU. */
static void print_execute(const Cpu *cpu, const StepResult *sr)
{
    unsigned rd = cpu->cu.rd;
    unsigned rs = cpu->cu.rs;
    const Alu *a = &cpu->alu;

    switch (cpu->cu.op) {
    case OP_HALT:
        printf("stop; HALTED <- 1");
        break;
    case OP_LOADI:
        printf("ALU PASS imm %u; R%u <- %u; Z <- %d",
               (unsigned)a->b, rd, (unsigned)a->out, cpu->z);
        break;
    case OP_LOAD:
        printf("MAR <- 0x%02X; READ [0x%02X]=0x%04X -> MDR; R%u <- %u; Z <- %d",
               (unsigned)sr->mem_addr, (unsigned)sr->mem_addr,
               (unsigned)sr->mem_data, rd, (unsigned)a->out, cpu->z);
        break;
    case OP_STORE:
        printf("MAR <- 0x%02X; MDR <- R%u (%u); WRITE MDR -> [0x%02X]",
               (unsigned)sr->mem_addr, rd, (unsigned)sr->mem_data,
               (unsigned)sr->mem_addr);
        break;
    case OP_ADD:
    case OP_SUB:
    case OP_MUL:
        printf("ALU R%u(%u) %s R%u(%u) = %u; R%u <- %u; Z <- %d",
               rd, (unsigned)a->a, alu_name(a->op), rs, (unsigned)a->b,
               (unsigned)a->out, rd, (unsigned)a->out, cpu->z);
        break;
    case OP_ADDI:
        printf("ALU R%u(%u) ADD imm(%d) = %u; R%u <- %u; Z <- %d",
               rd, (unsigned)a->a, sex_disp(cpu->cu.imm), (unsigned)a->out,
               rd, (unsigned)a->out, cpu->z);
        break;
    case OP_MOV:
        printf("ALU PASS R%u(%u); R%u <- %u; Z <- %d",
               rs, (unsigned)a->b, rd, (unsigned)a->out, cpu->z);
        break;
    case OP_CMP:
        printf("ALU R%u(%u) SUB R%u(%u) = %u; Z <- %d; no write",
               rd, (unsigned)a->a, rs, (unsigned)a->b, (unsigned)a->out, cpu->z);
        break;
    case OP_JMP:
        printf("PC <- 0x%02X", (unsigned)sr->jump_to);
        break;
    case OP_CALL:
        printf("SP <- 0x%02X; WRITE [0x%02X] <- PC (0x%02X); PC <- 0x%02X",
               (unsigned)cpu->sp, (unsigned)sr->stack_addr,
               (unsigned)sr->stack_data, (unsigned)sr->jump_to);
        break;
    case OP_RET:
        printf("READ [0x%02X]=0x%04X -> MDR; PC <- 0x%02X; SP <- 0x%02X",
               (unsigned)sr->stack_addr, (unsigned)sr->stack_data,
               (unsigned)cpu->pc, (unsigned)cpu->sp);
        break;
    case OP_STACK:
        if (rs == 1) {
            printf("READ [0x%02X]=0x%04X -> MDR; R%u <- %u; SP <- 0x%02X",
                   (unsigned)sr->stack_addr, (unsigned)sr->stack_data, rd,
                   (unsigned)sr->stack_data, (unsigned)cpu->sp);
        } else {
            printf("SP <- 0x%02X; WRITE [0x%02X] <- R%u (%u)",
                   (unsigned)cpu->sp, (unsigned)sr->stack_addr, rd,
                   (unsigned)sr->stack_data);
        }
        break;
    case OP_JZ:
    case OP_JNZ:
        if (sr->jump == 1) {
            printf("Z = %d -> taken; PC <- 0x%02X", cpu->z, (unsigned)sr->jump_to);
        } else {
            printf("Z = %d -> not taken; PC stays 0x%02X", cpu->z, (unsigned)cpu->pc);
        }
        break;
    default:
        printf("???");
        break;
    }
}

/* One value as: decimal, hex, binary nibbles. */
static void print_word_row(const char *lead, char mark, const char *name, u16 v)
{
    printf("%s%c%-3s = %5u  0x%04X  ", lead, mark, name, (unsigned)v, (unsigned)v);
    print_nibbles(v);
    printf("\n");
}

/* CPU state: SPR (PC IR MAR MDR SP Z), GPR R0-R3, ALU, clock, bus. */
static void print_cpu(const Machine *m, const Machine *prev, int initial)
{
    const Cpu *c = &m->cpu;
    const Cpu *p = &prev->cpu;
    static const char *rname[NREGS] = { "R0", "R1", "R2", "R3" };
    int i;

    printf("CPU  SPR  %cPC  = 0x%02X     %cIR  = 0x%04X  ",
           chg(!initial && c->pc != p->pc), (unsigned)c->pc,
           chg(!initial && c->ir != p->ir), (unsigned)c->ir);
    print_fields(c->ir);
    printf("\n");
    printf("          %cMAR = 0x%02X     %cMDR = 0x%04X   %cSP = 0x%02X   %cZ = %d\n",
           chg(!initial && c->mar != p->mar), (unsigned)c->mar,
           chg(!initial && c->mdr != p->mdr), (unsigned)c->mdr,
           chg(!initial && c->sp != p->sp), (unsigned)c->sp,
           chg(!initial && c->z != p->z), c->z);

    for (i = 0; i < NREGS; i++) {
        print_word_row(i == 0 ? "     GPR  " : "          ",
                       chg(!initial && c->r[i] != p->r[i]), rname[i], c->r[i]);
    }

    if (c->alu.op == ALU_NONE) {
        printf("     ALU   (not used this step)\n");
    } else {
        printf("     ALU   op = %s   zero = %d\n", alu_name(c->alu.op), c->alu.z);
        print_word_row("          ", ' ', "A", c->alu.a);
        print_word_row("          ", ' ', "B", c->alu.b);
        print_word_row("          ", ' ', "OUT", c->alu.out);
    }
    printf("     CLK   %lu ticks   HALTED = %d\n", c->clock, c->halted);
    printf("BUS       ADDR = 0x%02X  DATA = 0x%04X  CTRL = %s (last transfer)\n",
           (unsigned)m->bus.addr, (unsigned)m->bus.data, bus_name(m->bus.ctrl));
}

/* All 64 RAM words. '*' = changed this step, '>' = instruction executed. */
static void print_ram(const Machine *m, const Machine *prev, const Image *img,
                      int initial, int cursor)
{
    int i;

    printf("RAM  ADDR | HEX    | BINARY              | ASCII | DECODED / LABEL\n");
    for (i = 0; i < RAM_WORDS; i++) {
        char decoded[80];
        u16 word = m->ram.cell[i];
        int star;

        if (initial) {
            star = (img->kind[i] != KIND_EMPTY); /* placed by the load */
        } else {
            star = (word != prev->ram.cell[i]);
        }

        decode_cell(img, (u16)i, decoded, 80);
        printf("  %c%c 0x%02X | 0x%04X | ", star ? '*' : ' ',
               i == cursor ? '>' : ' ', i, (unsigned)word);
        print_nibbles(word);
        printf(" | %c%c    | %s\n",
               glyph((int)((word >> 8) & 0xFFu)),
               glyph((int)(word & 0xFFu)),
               decoded);
    }
}

/* Public wrapper: decoded text for one RAM word (used by layout.c). */
void display_cell(const Image *img, u16 addr, char *out, int cap)
{
    decode_cell(img, addr, out, cap);
}

/* Public wrapper: print the CPU state. */
void display_cpu(const Machine *m, const Machine *prev, int initial)
{
    print_cpu(m, prev, initial);
}

/* One instruction: FETCH, DECODE, EXECUTE clock ticks, then the CPU state. */
void display_step(int step, const Machine *m, const Machine *prev,
                  const Image *img, const StepResult *sr)
{
    const Cpu *c = &m->cpu;
    const char *mn;
    char text[80];

    disasm(sr->ir, img, text, 80);
    printf("STEP %02d | PC = 0x%02X | %s\n", step, (unsigned)sr->fetch_pc, text);

    printf("  CLK %3lu  FETCH    MAR <- PC; READ [0x%02X]=0x%04X -> MDR; IR <- MDR; "
           "PC <- 0x%02X\n",
           sr->clk, (unsigned)sr->fetch_pc, (unsigned)sr->ir,
           (unsigned)(sr->fetch_pc + 1));

    mn = op_name(c->cu.op);
    if (c->cu.op == OP_STACK) {
        mn = (c->cu.rs == 1) ? "POP" : "PUSH";
    }
    printf("  CLK %3lu  DECODE   IR = ", sr->clk + 1);
    print_fields(sr->ir);
    printf(" -> %s rd=R%u rs=R%u imm=0x%02X\n", mn,
           (unsigned)c->cu.rd, (unsigned)c->cu.rs, (unsigned)c->cu.imm);

    if (sr->fault != FAULT_OP) {
        printf("  CLK %3lu  EXECUTE  ", sr->clk + 2);
        print_execute(c, sr);
        printf("\n");
    }
    if (sr->fault != FAULT_NONE) {
        printf("FAULT: %s\n", fault_text(sr->fault));
    }

    print_cpu(m, prev, 0);
}

/* One step for programs A-D: the instruction plus the full RAM dump. */
void display_state(int step, const Machine *m, const Machine *prev,
                   const Image *img, int initial, const StepResult *sr)
{
    printf("--------------------------------------------------------------------------------\n");
    if (initial) {
        printf("STEP %02d | loaded into RAM | entry PC = 0x%02X\n", step,
               (unsigned)m->cpu.pc);
        print_cpu(m, prev, 1);
        print_ram(m, prev, img, 1, (int)m->cpu.pc);
        return;
    }
    display_step(step, m, prev, img, sr);
    print_ram(m, prev, img, 0, (int)sr->fetch_pc);
}
