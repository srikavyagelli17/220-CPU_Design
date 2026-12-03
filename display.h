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

#endif
