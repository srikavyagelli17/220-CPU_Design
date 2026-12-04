/* Program Layout & Execution: recursive factorial using the same CPU. */
#include "layout.h"
#include "cpu.h"

#include <stdio.h>

#define CODE_END   0x10
#define DATA_START 0x20
#define HEAP_START 0x28
#define STACK_START 0x30
#define FACTORIAL  0x05

/* C source translated below. */
static const char *c_source[] = {
    "int factorial(int n) {",
    "    if (n == 1) return 1;",
    "    return n * factorial(n - 1);",
    "}",
    "int main(void) { return factorial(5); }",
    0
};

/* Binary executable loaded into RAM by the loader. Four segments are visible:
 * code [00-0F], static data [20-27], heap [28-2F], stack [30-3F]. */
static const u16 executable[RAM_WORDS] = {
    0x1C01, 0x1005, 0xD005, 0x3020, 0x0000,
    0xF000, 0x9300, 0xB00D, 0x70FF, 0xD005,
    0xF500, 0x6100, 0xE000, 0x1001, 0xF500, 0xE000,
    [0x20] = 0x0000,
    [0x28] = 0x0000,
    [0x30] = 0x0000
};

static void bits(u16 v)
{
    int i;
    for (i = 15; i >= 0; i--) {
        printf("%c", (v & (1u << i)) ? '1' : '0');
        if (i == 12 || i == 8 || i == 4) printf(" ");
    }
}

static void segment(const Machine *m, int lo, int hi, const char *name)
{
    int i;
    printf("  %-12s 0x%02X-0x%02X\n", name, lo, hi);
    printf("    ADDR | BINARY              | HEX    | VALUE\n");
    for (i = lo; i <= hi; i++) {
        printf("    0x%02X | ", i);
        bits(m->ram.cell[i]);
        printf(" | 0x%04X | %5u\n", (unsigned)m->ram.cell[i],
               (unsigned)m->ram.cell[i]);
    }
}

static void layout_snapshot(const Machine *m, const char *title, int depth)
{
    printf("\n%s  recursive depth = %d  PC=0x%02X  SP=0x%02X\n",
           title, depth, (unsigned)m->cpu.pc, (unsigned)m->cpu.sp);
    segment(m, 0x00, 0x0F, "CODE/TEXT");
    segment(m, 0x20, 0x27, "STATIC DATA");
    segment(m, 0x28, 0x2F, "HEAP");
    segment(m, 0x30, 0x3F, "STACK");
}

int run_layout_demo(void)
{
    Machine m;
    StepResult sr;
    int depth = 0;
    int steps = 0;

    printf("\n================================================================================\n");
    printf("PROGRAM LAYOUT & EXECUTION: RECURSIVE FACTORIAL\n");
    printf("================================================================================\n");
    printf("C source translated to the binary executable:\n");
    for (steps = 0; c_source[steps] != 0; steps++) printf("    %s\n", c_source[steps]);
    printf("\nExecutable is manually loaded as binary words.\n");
    machine_load(&m, executable);
    layout_snapshot(&m, "AFTER EXECUTABLE LOAD", 0);

    steps = 0;
    while (!m.cpu.halted && steps < MAX_STEPS) {
        int cont;
        cont = cpu_step(&m, &sr);
        if (!sr.ran) break;
        steps++;
        if (sr.ir == 0xD005 && sr.jump == 1) {
            depth++;
            layout_snapshot(&m, "AFTER RECURSIVE CALL", depth);
        }
        if (sr.ir == 0xE000 && depth > 0) {
            layout_snapshot(&m, "AFTER RETURN", depth);
            depth--;
        }
        if (!cont) break;
    }
    layout_snapshot(&m, "FINAL PROGRAM STATE", 0);
    printf("RECURSIVE RESULT: RAM[0x20] = %u  expected 120  %s\n",
           (unsigned)m.ram.cell[0x20],
           m.ram.cell[0x20] == 120 ? "PASS" : "FAIL");
    return m.ram.cell[0x20] == 120 && m.cpu.halted;
}
