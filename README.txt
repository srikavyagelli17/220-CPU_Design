16-bit CPU simulator (CPU + Bus + RAM) written entirely in C.
The source uses only the C standard I/O function printf() for console output;
all CPU, assembler, bus, RAM, and display logic is implemented by the project.
Runs four example programs and a recursive-factorial Program Layout demonstration.

Compile:
  make
  (or) gcc -std=c99 -Wall -Wextra -o cpu main.c cpu.c assembler.c display.c programs.c layout.c

Run:
  ./cpu                 run everything (programs A-D and L)
  ./cpu L               run only program L, the recursive program layout demo
  ./cpu A               run only program A
  ./cpu B D             run selected programs B and D
  ./cpu | less          page through the trace (space = next page, q = quit)
  ./cpu > output.txt    save the full trace to a file

Programs:
  A  add two numbers       (5 + 7 = 12)   C -> assembly -> hand-encoded binary
  B  multiply two numbers  (6 * 7 = 42)   C -> assembly -> hand-encoded binary
  C  8^2                   (64)           written directly in assembly
  D  8!                    (40320)        C -> assembly -> hand-encoded binary
  L  factorial(5), recursive (120)       C -> assembly -> hand-encoded binary

Files:
  cpu.h / cpu.c              CPU (GPR, SPR, ALU, control unit, clock), bus, RAM; fetch-decode-execute
  programs.c                 C source, assembly, and hand-encoded machine code for each program
  assembler.c                checks the hand encoding and supplies labels for the trace
  display.c                  ISA table and trace printing
  main.c                     loads each program into RAM and runs it
  layout.c / layout.h        program L: recursive factorial and four-segment layout

Output:
- Machine summary and instruction encoding table, printed once
- Per program: C source, assembly, hand-translation table (checked against the assembler)
- STEP 00: RAM right after the manual load
- Every step: one line per clock tick (FETCH, DECODE, EXECUTE), then
  CPU SPR (PC IR MAR MDR SP Z), GPR (R0-R3), ALU (op, inputs, output), clock, bus, and
  all 64 RAM words (address, hex, binary, ASCII, decoded instruction or data label)
- '*' marks anything that changed this step; '>' marks the instruction executed
- One RESULT line per program with the expected value and PASS or FAIL

Program L (Program Layout & Execution):
- C source with main() calling the recursive factorial(n), its hand-translated
  assembly, and the hand-encoded binary (checked against the assembler)
- Memory map: CODE 0x00-0x0F, unused 0x10-0x1F, STATIC DATA 0x20-0x27
  (global result), HEAP 0x28-0x2F (empty, no malloc), STACK 0x30-0x3F
- Stack frame per call: return address (pushed by CALL), saved n (PUSH R0);
  n and the return value are passed in R0
- Every instruction: clock stages and CPU (SPR, GPR, ALU, bus)
- All four segments (hex, binary, ASCII, contents) after loading, after each
  recursive call (taken once the frame is complete, after PUSH R0), after each
  return, and at the end; every stack word is labelled with its frame, and
  '>' marks SP

Clean submission ZIP (run this from the project directory):
  COPYFILE_DISABLE=1 zip -r -X cpu_project.zip \
    *.c *.h Makefile README.txt output.txt

Do not include the generated executable, .git, __MACOSX, or Mac metadata files
in the submission ZIP. The executable is recreated by running make.
