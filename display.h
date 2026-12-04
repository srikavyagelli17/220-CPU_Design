/* display.h
 * Encoding table, source listings, hand-translation table,
 * and the per-step trace (clock stages, CPU, bus, RAM).
 */

#ifndef DISPLAY_H
#define DISPLAY_H

#include "assembler.h"

/* Print the machine summary and ISA table once. */
void display_isa(void);

/* Print a heading and each source line. */
void display_listing(const char *heading, const char **lines);

/* Print the hand-encoded words that are loaded into RAM, and whether
 * they match what the assembler produced.
 */
void display_hand(const Image *img, const u16 *hand, int matches);

/* One trace frame. initial = 1 is the dump right after loading (sr unused).
 * prev is the machine before this instruction, used to mark changes with '*'.
 */
void display_state(int step, const Machine *m, const Machine *prev,
                   const Image *img, int initial, const StepResult *sr);

/* The decoded instruction or data label for one RAM word, as in the RAM dump. */
void display_cell(const Image *img, u16 addr, char *out, int cap);

/* CPU block only: SPR, GPR, ALU, clock, bus. */
void display_cpu(const Machine *m, const Machine *prev, int initial);

/* One executed instruction: STEP header, FETCH/DECODE/EXECUTE ticks, CPU block.
 * Same as display_state without the RAM dump.
 */
void display_step(int step, const Machine *m, const Machine *prev,
                  const Image *img, const StepResult *sr);

#endif
