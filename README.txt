16-bit CPU simulator (CPU + Bus + RAM) written in C.
Runs four example programs and shows the CPU, bus, and RAM after every instruction.

Compile:
  make
  (or) gcc -std=c99 -Wall -Wextra -o cpu main.c cpu.c assembler.c display.c programs.c

Run:
  ./cpu                 run all four programs, print the trace to the screen
  ./cpu A               run only program A (any of A B C D; e.g. ./cpu B D)
  ./cpu | less          page through the trace (space = next page, q = quit)
  ./cpu > output.txt    save the full trace to a file

Programs:
  A  add two numbers       (5 + 7 = 12)   C -> assembly -> hand-encoded binary
  B  multiply two numbers  (6 * 7 = 42)   C -> assembly -> hand-encoded binary
  C  8^2                   (64)           written directly in assembly
  D  8!                    (40320)        C -> assembly -> hand-encoded binary

Files:
  cpu.h / cpu.c              CPU (GPR, SPR, ALU, control unit, clock), bus, RAM; fetch-decode-execute
  programs.c                 C source, assembly, and hand-encoded machine code for each program
  assembler.c                checks the hand encoding and supplies labels for the trace
  display.c                  ISA table and trace printing
  main.c                     loads each program into RAM and runs it

Output:
- Machine summary and instruction encoding table, printed once
- Per program: C source, assembly, hand-translation table (checked against the assembler)
- STEP 00: RAM right after the manual load
- Every step: one line per clock tick (FETCH, DECODE, EXECUTE), then
  CPU SPR (PC IR MAR MDR Z), GPR (R0-R3), ALU (op, inputs, output), clock, bus, and
  all 32 RAM words (address, hex, binary, ASCII, decoded instruction or data label)
- '*' marks anything that changed this step; '>' marks the instruction executed
- One RESULT line per program with the expected value and PASS or FAIL

Zip (source only; do not zip the folder, or .git and __MACOSX get included):
  COPYFILE_DISABLE=1 zip -r -X cpu_project.zip *.c *.h Makefile README.txt output.txt
