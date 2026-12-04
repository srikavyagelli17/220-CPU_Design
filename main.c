/* main.c
 * For each example program:
 *   1. print the C source (if any) and its hand-translated assembly
 *   2. print the hand-encoded machine code and check it against the assembler
 *   3. load the hand-encoded words into RAM (manual load) and dump RAM
 *   4. run the fetch-decode-execute cycle one instruction at a time,
 *      printing the clock stages, CPU (SPR, GPR, ALU), bus, and RAM each step
 *   5. print PASS / FAIL from the result word
 * Usage: ./cpu [A] [B] [C] [D] [L]   (no arguments runs everything)
 */

#include "cpu.h"
#include "assembler.h"
#include "display.h"
#include "programs.h"
#include "layout.h"

#include <stdio.h>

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

/* Returns 1 when the result word matches the expected value. */
static int run_program(const Program *p)
{
    Image img;
    Machine m;
    Machine prev;
    int steps = 0;
    int slot;
    int matches;
    unsigned actual;
    int pass;
    int hit_limit = 0;

    printf("================================================================================\n");
    printf("%s\n", p->title);
    printf("================================================================================\n");
    if (p->c_src != 0) {
        display_listing("C program:", p->c_src);
    }
    display_listing(p->c_src != 0 ? "Assembly (translated by hand from the C):" : "Assembly:",
                    p->asm_src);

    /* The assembler is used only for labels (for the trace) and to check the hand encoding. */
    if (assemble(p->asm_src, &img) != 0) {
        printf("RESULT: %s = ?  expected %u  FAIL\n\n", p->expr, p->expected);
        return 0;
    }
    matches = same_words(p->hand, img.ram);
    display_hand(&img, p->hand, matches);

    machine_load(&m, p->hand); /* manual load of the hand-encoded words */
    prev = m;
    display_state(0, &m, &prev, &img, 1, 0);

    while (steps < MAX_STEPS) {
        StepResult sr;
        int cont;

        prev = m;
        cont = cpu_step(&m, &sr);
        if (!sr.ran) {
            if (sr.fault != FAULT_NONE) {
                printf("FAULT before fetch (code %d)\n", sr.fault);
            }
            break;
        }
        steps++;
        display_state(steps, &m, &prev, &img, 0, &sr);
        if (!cont) {
            break;
        }
    }
    if (steps >= MAX_STEPS && !m.cpu.halted) {
        hit_limit = 1;
        printf("STOPPED: step limit %d reached\n", MAX_STEPS);
    }

    printf("--------------------------------------------------------------------------------\n");
    slot = label_addr(&img, p->result_label);
    if (slot < 0) {
        printf("RESULT: %s = ?  expected %u  FAIL\n\n", p->expr, p->expected);
        return 0;
    }
    actual = m.ram.cell[slot];
    pass = (matches && !hit_limit && m.cpu.halted && actual == p->expected);
    printf("RESULT: %s = %u  expected %u  (%d instructions, %lu clock ticks)  %s\n\n",
           p->expr, actual, p->expected, steps, m.cpu.clock, pass ? "PASS" : "FAIL");
    return pass;
}

static void usage(const char *prog)
{
    printf("usage: %s [A] [B] [C] [D] [L]\n", prog);
    printf("  no arguments  run everything\n");
    printf("  A  add two numbers   B  multiply two numbers   C  8^2   D  8!\n");
    printf("  L  program layout & execution (recursive factorial)\n");
}

int main(int argc, char **argv)
{
    int want[16] = { 0 };
    int want_layout = (argc == 1);
    int i;
    int ran = 0;
    int passed = 0;

    /* Pick programs by letter (A-D, L; either case). No arguments runs all. */
    for (i = 1; i < argc; i++) {
        char c = argv[i][0];
        int k;

        if (c >= 'a' && c <= 'z') {
            c = (char)(c - 'a' + 'A');
        }
        if (c == 'L' && argv[i][1] == 0) {
            want_layout = 1;
            continue;
        }
        k = c - 'A';
        if (argv[i][1] != 0 || k < 0 || k >= nprograms) {
            usage(argv[0]);
            return 2;
        }
        want[k] = 1;
    }

    display_isa();
    for (i = 0; i < nprograms; i++) {
        if (argc > 1 && !want[i]) {
            continue;
        }
        ran++;
        passed += run_program(&programs[i]);
    }
    if (want_layout) {
        ran++;
        passed += run_layout_demo();
    }

    if (passed == ran) {
        printf("ALL %d PROGRAM%s PASSED\n", ran, ran == 1 ? "" : "S");
        return 0;
    }
    printf("DONE WITH FAILURES (%d of %d passed)\n", passed, ran);
    return 1;
}
