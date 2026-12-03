/* programs.c
 * A: add two numbers       C -> assembly -> hand-encoded binary
 * B: multiply two numbers  C -> assembly -> hand-encoded binary
 * C: 8^2                   written directly in assembly -> hand-encoded binary
 * D: 8!                    C -> assembly -> hand-encoded binary
 *
 * Each assembly line carries the C line it came from after ';'.
 * Hand encoding: [opcode:4][rd:2][rs:2][imm/addr:8], see the ISA table.
 */

#include "programs.h"

/* ---------------- A: add two numbers ---------------- */

static const char *add_c[] = {
    "int add(void) {",
    "    int a = 5;",
    "    int b = 7;",
    "    int sum = a + b;",
    "    return sum;",
    "}",
    0
};

static const char *add_asm[] = {
    "LOAD R0, [A]       ; a",
    "LOAD R1, [B]       ; b",
    "ADD R0, R1         ; a + b",
    "STORE R0, [SUM]    ; int sum = a + b;",
    "HALT               ; return sum;",
    ".ORG 0x10",
    "A: .WORD 5         ; int a = 5;",
    "B: .WORD 7         ; int b = 7;",
    "SUM: .WORD 0       ; int sum;",
    0
};

static const u16 add_hand[RAM_WORDS] = {
    /* 0x00 LOAD  R0, [0x10]  0010 00 00 00010000 */ 0x2010,
    /* 0x01 LOAD  R1, [0x11]  0010 01 00 00010001 */ 0x2411,
    /* 0x02 ADD   R0, R1      0100 00 01 00000000 */ 0x4100,
    /* 0x03 STORE R0, [0x12]  0011 00 00 00010010 */ 0x3012,
    /* 0x04 HALT              0000 00 00 00000000 */ 0x0000,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    /* 0x10 A   = 5 */ 0x0005,
    /* 0x11 B   = 7 */ 0x0007,
    /* 0x12 SUM = 0 */ 0x0000,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0
};

/* ---------------- B: multiply two numbers ---------------- */

static const char *mul_c[] = {
    "int multiply(void) {",
    "    int a = 6;",
    "    int b = 7;",
    "    int product = a * b;",
    "    return product;",
    "}",
    0
};

static const char *mul_asm[] = {
    "LOAD R0, [A]         ; a",
    "LOAD R1, [B]         ; b",
    "MUL R0, R1           ; a * b",
    "STORE R0, [PRODUCT]  ; int product = a * b;",
    "HALT                 ; return product;",
    ".ORG 0x10",
    "A: .WORD 6           ; int a = 6;",
    "B: .WORD 7           ; int b = 7;",
    "PRODUCT: .WORD 0     ; int product;",
    0
};

static const u16 mul_hand[RAM_WORDS] = {
    /* 0x00 LOAD  R0, [0x10]  0010 00 00 00010000 */ 0x2010,
    /* 0x01 LOAD  R1, [0x11]  0010 01 00 00010001 */ 0x2411,
    /* 0x02 MUL   R0, R1      0110 00 01 00000000 */ 0x6100,
    /* 0x03 STORE R0, [0x12]  0011 00 00 00010010 */ 0x3012,
    /* 0x04 HALT              0000 00 00 00000000 */ 0x0000,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    /* 0x10 A       = 6 */ 0x0006,
    /* 0x11 B       = 7 */ 0x0007,
    /* 0x12 PRODUCT = 0 */ 0x0000,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0
};

/* ---------------- C: 8^2, written directly in assembly ---------------- */

static const char *pow_asm[] = {
    "LOADI R2, 1          ; acc = 1",
    "LOADI R0, 8          ; base = 8",
    "LOADI R1, 2          ; exp = 2",
    "LOADI R3, 1          ; one = 1",
    "LOOP: MUL R2, R0     ; acc = acc * base",
    "SUB R1, R3           ; exp = exp - 1",
    "JNZ LOOP             ; repeat while exp != 0",
    "STORE R2, [RESULT]   ; RESULT = acc",
    "HALT",
    ".ORG 0x10",
    "RESULT: .WORD 0",
    0
};

static const u16 pow_hand[RAM_WORDS] = {
    /* 0x00 LOADI R2, 1       0001 10 00 00000001 */ 0x1801,
    /* 0x01 LOADI R0, 8       0001 00 00 00001000 */ 0x1008,
    /* 0x02 LOADI R1, 2       0001 01 00 00000010 */ 0x1402,
    /* 0x03 LOADI R3, 1       0001 11 00 00000001 */ 0x1C01,
    /* 0x04 MUL   R2, R0      0110 10 00 00000000 */ 0x6800,
    /* 0x05 SUB   R1, R3      0101 01 11 00000000 */ 0x5700,
    /* 0x06 JNZ   0x04        1100 00 00 00000100 */ 0xC004,
    /* 0x07 STORE R2, [0x10]  0011 10 00 00010000 */ 0x3810,
    /* 0x08 HALT              0000 00 00 00000000 */ 0x0000,
    0, 0, 0, 0, 0, 0, 0,
    /* 0x10 RESULT = 0 */ 0x0000,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0
};

/* ---------------- D: 8! ---------------- */

static const char *fact_c[] = {
    "int factorial(void) {",
    "    int result = 1;",
    "    int n = 8;",
    "    int one = 1;",
    "    int zero = 0;",
    "    while (n != zero) {",
    "        result = result * n;",
    "        n = n - one;",
    "    }",
    "    return result;",
    "}",
    0
};

static const char *fact_asm[] = {
    "LOADI R1, 1              ; int result = 1;",
    "LOADI R0, 8              ; int n = 8;",
    "LOADI R2, 1              ; int one = 1;",
    "LOADI R3, 0              ; int zero = 0;",
    "LOOP: CMP R0, R3         ; while (n != zero) {",
    "JZ DONE                  ;     exit when n == zero",
    "MUL R1, R0               ;     result = result * n;",
    "SUB R0, R2               ;     n = n - one;",
    "JMP LOOP                 ; }",
    "DONE: STORE R1, [RESULT] ; return result;",
    "HALT",
    ".ORG 0x10",
    "RESULT: .WORD 0",
    0
};

static const u16 fact_hand[RAM_WORDS] = {
    /* 0x00 LOADI R1, 1       0001 01 00 00000001 */ 0x1401,
    /* 0x01 LOADI R0, 8       0001 00 00 00001000 */ 0x1008,
    /* 0x02 LOADI R2, 1       0001 10 00 00000001 */ 0x1801,
    /* 0x03 LOADI R3, 0       0001 11 00 00000000 */ 0x1C00,
    /* 0x04 CMP   R0, R3      1001 00 11 00000000 */ 0x9300,
    /* 0x05 JZ    0x09        1011 00 00 00001001 */ 0xB009,
    /* 0x06 MUL   R1, R0      0110 01 00 00000000 */ 0x6400,
    /* 0x07 SUB   R0, R2      0101 00 10 00000000 */ 0x5200,
    /* 0x08 JMP   0x04        1010 00 00 00000100 */ 0xA004,
    /* 0x09 STORE R1, [0x10]  0011 01 00 00010000 */ 0x3410,
    /* 0x0A HALT              0000 00 00 00000000 */ 0x0000,
    0, 0, 0, 0, 0,
    /* 0x10 RESULT = 0 */ 0x0000,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0
};

const Program programs[] = {
    { "PROGRAM A: ADD TWO NUMBERS (5 + 7)", add_c, add_asm, add_hand,
      "SUM", "5 + 7", 12u },
    { "PROGRAM B: MULTIPLY TWO NUMBERS (6 * 7)", mul_c, mul_asm, mul_hand,
      "PRODUCT", "6 * 7", 42u },
    { "PROGRAM C: 8^2 (written directly in assembly)", 0, pow_asm, pow_hand,
      "RESULT", "8^2", 64u },
    { "PROGRAM D: 8! (C translated to assembly)", fact_c, fact_asm, fact_hand,
      "RESULT", "8!", 40320u },
};

const int nprograms = (int)(sizeof programs / sizeof programs[0]);
