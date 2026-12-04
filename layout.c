/* layout.c
 * Program Layout & Execution: a recursive factorial run on the same CPU.
 *
 *   C source -> assembly (by hand) -> binary (by hand) -> manual load into RAM
 *
 * Memory map (64 words):
 *   0x00-0x0F  CODE / TEXT    the executable
 *   0x10-0x1F  unused
 *   0x20-0x27  STATIC DATA    global int result
 *   0x28-0x2F  HEAP           empty (the program never calls malloc)
 *   0x30-0x3F  STACK          grows down from SP = 0x40
 *
 * Each call frame on the stack is two words:
 *   [higher address] return address   (pushed by CALL)
 *   [lower address]  saved n          (pushed by PUSH R0)
 * The argument n and the return value travel in R0.
 *
 * Output: every instruction (clock stages + CPU), and the four segments
 * after loading, after each recursive call (once its frame is complete,
 * i.e. after PUSH R0), after each return, and at the end.
 */

#include "layout.h"
#include "assembler.h"
#include "display.h"

#include <stdio.h>

#define CODE_LO    0x00
#define CODE_HI    0x0F
#define UNUSED_LO  0x10
#define UNUSED_HI  0x1F
#define DATA_LO    0x20
#define DATA_HI    0x27
#define HEAP_LO    0x28
#define HEAP_HI    0x2F
#define STACK_LO   0x30
#define STACK_HI   0x3F

#define NOTE_LEN   48
#define MAX_DEPTH  16

static const char *c_source[] = {
    "int result;                     /* global -> static data segment */",
    "",
    "int factorial(int n) {",
    "    if (n == 1) return 1;",
    "    return n * factorial(n - 1);",
    "}",
    "",
    "int main(void) {",
    "    result = factorial(5);",
    "    return 0;",
    "}",
    0
};

static const char *asm_source[] = {
    "MAIN: LOADI R3, 1      ; constant 1 for the test n == 1",
    "LOADI R0, 5            ; argument n = 5",
    "CALL FACT              ; factorial(5)",
    "STORE R0, [RESULT]     ; result = factorial(5);",
    "HALT                   ; return 0;",
    "FACT: PUSH R0          ; save n in this call's frame",
    "CMP R0, R3             ; if (n == 1)",
    "JZ BASE                ;     goto base case",
    "ADDI R0, -1            ; n - 1",
    "CALL FACT              ; factorial(n - 1), result in R0",
    "POP R1                 ; R1 = saved n",
    "MUL R0, R1             ; n * factorial(n - 1)",
    "RET                    ; return it in R0",
    "BASE: LOADI R0, 1      ; return 1;",
    "POP R1                 ; drop saved n",
    "RET",
    ".ORG 0x20",
    "RESULT: .WORD 0        ; int result;",
    0
};

/* The executable, encoded by hand: [opcode:4][rd:2][rs:2][imm/addr:8]. */
static const u16 executable[RAM_WORDS] = {
    /* 0x00 MAIN: LOADI R3, 1  0001 11 00 00000001 */ 0x1C01,
    /* 0x01 LOADI R0, 5        0001 00 00 00000101 */ 0x1005,
    /* 0x02 CALL  0x05         1101 00 00 00000101 */ 0xD005,
    /* 0x03 STORE R0, [0x20]   0011 00 00 00100000 */ 0x3020,
    /* 0x04 HALT               0000 00 00 00000000 */ 0x0000,
    /* 0x05 FACT: PUSH R0      1111 00 00 00000000 */ 0xF000,
    /* 0x06 CMP   R0, R3       1001 00 11 00000000 */ 0x9300,
    /* 0x07 JZ    0x0D         1011 00 00 00001101 */ 0xB00D,
    /* 0x08 ADDI  R0, -1       0111 00 00 11111111 */ 0x70FF,
    /* 0x09 CALL  0x05         1101 00 00 00000101 */ 0xD005,
    /* 0x0A POP   R1           1111 01 01 00000000 */ 0xF500,
    /* 0x0B MUL   R0, R1       0110 00 01 00000000 */ 0x6100,
    /* 0x0C RET                1110 00 00 00000000 */ 0xE000,
    /* 0x0D BASE: LOADI R0, 1  0001 00 00 00000001 */ 0x1001,
    /* 0x0E POP   R1           1111 01 01 00000000 */ 0xF500,
    /* 0x0F RET                1110 00 00 00000000 */ 0xE000,
    /* 0x10-0x1F unused; 0x20 RESULT = 0; heap and stack start empty */
};

/* What each stack word holds right now, e.g. "frame 2: saved n = 4".
 * print_segments() uses it to label the live part of the stack. */
static char stack_note[RAM_WORDS][NOTE_LEN];

/* Tiny string builder (the project uses no C library besides printf). */
static void s_clear(char *b)
{
    b[0] = 0;
}

static void s_str(char *b, int cap, const char *t)
{
    int n = 0;
    while (b[n] != 0) {
        n++;
    }
    while (*t != 0 && n < cap - 1) {
        b[n++] = *t++;
    }
    b[n] = 0;
}

static void s_dec(char *b, int cap, unsigned v)
{
    char tmp[12];
    char one[2];
    int i = 0;

    do {
        tmp[i++] = (char)('0' + v % 10u);
        v /= 10u;
    } while (v > 0u && i < (int)sizeof tmp);
    one[1] = 0;
    while (i > 0) {
        one[0] = tmp[--i];
        s_str(b, cap, one);
    }
}

static void s_hex2(char *b, int cap, unsigned v)
{
    const char *hex = "0123456789ABCDEF";
    char t[5];
    t[0] = '0';
    t[1] = 'x';
    t[2] = hex[(v >> 4) & 0xFu];
    t[3] = hex[v & 0xFu];
    t[4] = 0;
    s_str(b, cap, t);
}

static char glyph(unsigned c)
{
    return (c >= 32 && c <= 126) ? (char)c : '.';
}

static void print_bits16(u16 v)
{
    int i;
    for (i = 15; i >= 0; i--) {
        printf("%c", (v & (1u << i)) ? '1' : '0');
        if (i == 12 || i == 8 || i == 4) {
            printf(" ");
        }
    }
}

/* Print one memory word: address, hex, binary, ASCII, and what it holds. */
static void row(const Machine *m, int addr, const char *mark, const char *what)
{
    u16 w = m->ram.cell[addr];
    printf("  %-2s 0x%02X | 0x%04X | ", mark, addr, (unsigned)w);
    print_bits16(w);
    printf(" | %c%c    | %s\n", glyph((w >> 8) & 0xFFu), glyph(w & 0xFFu), what);
}

/* Segment title line and column headings. */
static void seg_header(const char *name, int lo, int hi, const char *note)
{
    printf("  %s  0x%02X-0x%02X  %s\n", name, lo, hi, note);
    printf("     ADDR | HEX    | BINARY              | ASCII | CONTENTS\n");
}

/* Print the four segments (code, static data, heap, stack) of the layout. */
static void print_segments(const Machine *m, const Image *img)
{
    char text[64];
    int sp = (int)m->cpu.sp;
    int i;
    int unused_zero = 1;

    seg_header("CODE / TEXT", CODE_LO, CODE_HI, "(executable; > = next instruction)");
    for (i = CODE_LO; i <= CODE_HI; i++) {
        display_cell(img, (u16)i, text, (int)sizeof text);
        row(m, i, (!m->cpu.halted && i == (int)m->cpu.pc) ? ">" : "", text);
    }

    for (i = UNUSED_LO; i <= UNUSED_HI; i++) {
        if (m->ram.cell[i] != 0) {
            unused_zero = 0;
        }
    }
    printf("  (0x%02X-0x%02X unused%s)\n", UNUSED_LO, UNUSED_HI,
           unused_zero ? ", all 0x0000" : "");

    seg_header("STATIC DATA", DATA_LO, DATA_HI, "(globals)");
    for (i = DATA_LO; i <= DATA_HI; i++) {
        const char *lab = label_at(img, (u16)i);
        if (lab != 0) {
            s_clear(text);
            s_str(text, (int)sizeof text, "int result = ");
            s_dec(text, (int)sizeof text, m->ram.cell[i]);
            row(m, i, "", text);
        } else {
            row(m, i, "", "--");
        }
    }

    seg_header("HEAP", HEAP_LO, HEAP_HI, "(empty: no malloc in this program)");
    for (i = HEAP_LO; i <= HEAP_HI; i++) {
        row(m, i, "", "--");
    }

    seg_header("STACK", STACK_LO, STACK_HI, "(grows down; > = SP, top of stack)");
    for (i = STACK_LO; i <= STACK_HI; i++) {
        const char *what;
        if (i >= sp && stack_note[i][0] != 0) {
            what = stack_note[i];
        } else if (m->ram.cell[i] != 0) {
            what = "free (old value, popped)";
        } else {
            what = "free";
        }
        row(m, i, i == sp ? ">" : "", what);
    }
    if (sp > STACK_HI) {
        printf("  >  SP = 0x%02X: stack is empty\n", (unsigned)sp);
    }
}

/* One full memory picture with a title, e.g. "AFTER CALL 2: factorial(4)". */
static void snapshot(const Machine *m, const Image *img, const char *title)
{
    printf("\n################################################################################\n");
    printf("MEMORY LAYOUT: %s\n", title);
    if (m->cpu.halted) {
        printf("HALTED (HALT at 0x%02X)   SP = 0x%02X   R0 = %u\n",
               (unsigned)(m->cpu.pc - 1), (unsigned)m->cpu.sp, (unsigned)m->cpu.r[0]);
    } else {
        printf("next PC = 0x%02X   SP = 0x%02X   R0 = %u\n",
               (unsigned)m->cpu.pc, (unsigned)m->cpu.sp, (unsigned)m->cpu.r[0]);
    }
    printf("################################################################################\n");
    print_segments(m, img);
    printf("\n");
}

/* 1 if the hand-encoded words equal the assembler output, else 0. */
static int same_words(const u16 *a, const u16 *b)
{
    int i;
    for (i = 0; i < RAM_WORDS; i++) {
        if (a[i] != b[i]) {
            return 0;
        }
    }
    return 1;
}

/* Load the executable, run it one instruction at a time, and print the
 * memory layout at every call, return, and at the end. Returns 1 on PASS. */
int run_layout_demo(void)
{
    Image img;
    Machine m;
    Machine prev;
    StepResult sr;
    char title[80];
    unsigned arg[MAX_DEPTH];
    int depth = 0;
    int frame_pending = 0;  /* CALL done, waiting for PUSH R0 to finish the frame */
    int ncalls = 0;
    int steps = 0;
    int matches;
    int fact;
    int slot;
    int pass;
    int i;

    printf("================================================================================\n");
    printf("PROGRAM L: PROGRAM LAYOUT & EXECUTION (recursive factorial)\n");
    printf("================================================================================\n");
    display_listing("C program:", c_source);
    display_listing("Assembly (translated by hand from the C):", asm_source);

    /* The assembler only supplies labels for the listing and checks the hand encoding. */
    if (assemble(asm_source, &img) != 0) {
        printf("RECURSIVE RESULT: assembly failed  FAIL\n\n");
        return 0;
    }
    matches = same_words(executable, img.ram);
    display_hand(&img, executable, matches);
    fact = label_addr(&img, "FACT");
    slot = label_addr(&img, "RESULT");

    printf("Stack frame (one per call to factorial), SP = top of stack:\n");
    printf("    higher address  | return address |  pushed by CALL\n");
    printf("    lower address   | saved n        |  pushed by PUSH R0  <- SP\n");
    printf("Argument n and return value are passed in R0.\n\n");

    for (i = 0; i < RAM_WORDS; i++) {
        stack_note[i][0] = 0;
    }
    machine_load(&m, executable); /* manual load of the hand-encoded binary */
    printf("--------------------------------------------------------------------------------\n");
    printf("STEP 00 | executable loaded into RAM | entry PC = 0x%02X\n", (unsigned)m.cpu.pc);
    display_cpu(&m, &m, 1);
    snapshot(&m, &img, "AFTER LOADING THE EXECUTABLE");

    while (steps < MAX_STEPS) {
        unsigned op;
        int cont;
        char *note;

        prev = m;
        cont = cpu_step(&m, &sr);
        if (!sr.ran) {
            break;
        }
        steps++;
        printf("--------------------------------------------------------------------------------\n");
        display_step(steps, &m, &prev, &img, &sr);

        op = (unsigned)((sr.ir >> 12) & 0xFu);
        if (op == OP_CALL && sr.fault == FAULT_NONE) {
            const char *caller = ((int)sr.stack_data < fact) ? "main" : "fact";
            if (depth < MAX_DEPTH) {
                arg[depth] = m.cpu.r[0];
            }
            depth++;
            ncalls++;
            note = stack_note[sr.stack_addr];
            s_clear(note);
            s_str(note, NOTE_LEN, "frame ");
            s_dec(note, NOTE_LEN, (unsigned)depth);
            s_str(note, NOTE_LEN, ": return ");
            s_hex2(note, NOTE_LEN, sr.stack_data);
            s_str(note, NOTE_LEN, " (");
            s_str(note, NOTE_LEN, caller);
            s_str(note, NOTE_LEN, ")");
            s_clear(title);
            s_str(title, (int)sizeof title, "AFTER CALL ");
            s_dec(title, (int)sizeof title, (unsigned)ncalls);
            s_str(title, (int)sizeof title, ": factorial(");
            s_dec(title, (int)sizeof title, depth <= MAX_DEPTH ? arg[depth - 1] : 0u);
            s_str(title, (int)sizeof title, "), frame complete");
            frame_pending = 1;  /* snapshot after PUSH R0 saves n */
        } else if (op == OP_STACK && sr.fault == FAULT_NONE) {
            if (((sr.ir >> 8) & 0x3u) == 0) {
                note = stack_note[sr.stack_addr];
                s_clear(note);
                s_str(note, NOTE_LEN, "frame ");
                s_dec(note, NOTE_LEN, (unsigned)depth);
                s_str(note, NOTE_LEN, ": saved n = ");
                s_dec(note, NOTE_LEN, sr.stack_data);
                if (frame_pending) {
                    snapshot(&m, &img, title);
                    frame_pending = 0;
                }
            } else {
                stack_note[sr.stack_addr][0] = 0;
            }
        } else if (op == OP_RET && sr.fault == FAULT_NONE && depth > 0) {
            stack_note[sr.stack_addr][0] = 0;
            s_clear(title);
            s_str(title, (int)sizeof title, "AFTER RETURN: factorial(");
            s_dec(title, (int)sizeof title, depth <= MAX_DEPTH ? arg[depth - 1] : 0u);
            s_str(title, (int)sizeof title, ") = ");
            s_dec(title, (int)sizeof title, m.cpu.r[0]);
            depth--;
            snapshot(&m, &img, title);
        }
        if (!cont) {
            break;
        }
    }

    snapshot(&m, &img, "END OF PROGRAM");
    pass = (matches && slot >= 0 && m.cpu.halted && m.ram.cell[slot] == 120u);
    printf("--------------------------------------------------------------------------------\n");
    printf("RESULT: result = factorial(5) = %u  expected 120  %s\n",
           slot >= 0 ? (unsigned)m.ram.cell[slot] : 0u, pass ? "PASS" : "FAIL");
    printf("        %d instructions, %d calls, %lu clock ticks\n\n",
           steps, ncalls, m.cpu.clock);
    return pass;
}
