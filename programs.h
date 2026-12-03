/* programs.h
 * The example programs. Each has:
 *   - C source (or 0 if written directly in assembly)
 *   - assembly, hand-translated from the C
 *   - machine code encoded by hand, which is what gets loaded into RAM
 */

#ifndef PROGRAMS_H
#define PROGRAMS_H

#include "cpu.h"

typedef struct {
    const char *title;
    const char **c_src;      /* NULL-terminated, or 0 */
    const char **asm_src;    /* NULL-terminated */
    const u16 *hand;         /* RAM_WORDS words, encoded by hand */
    const char *result_label;
    const char *expr;
    unsigned expected;
} Program;

extern const Program programs[];
extern const int nprograms;

#endif
