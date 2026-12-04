16-bit CPU simulator (CPU + Bus + RAM) written entirely in C.
The source uses only the C standard I/O function printf() for console output;
all CPU, assembler, bus, RAM, and display logic is implemented by the project.
Runs four example programs and a recursive-factorial Program Layout demonstration.

Compile:
  make
  (or) gcc -std=c99 -Wall -Wextra -o cpu main.c cpu.c assembler.c display.c programs.c layout.c

Run:
  ./cpu                 run all programs and the recursive layout demonstration
  ./cpu A               run only program A
  ./cpu B D             run selected programs B and D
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
  layout.c / layout.h        binary recursive factorial and four-segment trace

Output:
- Machine summary and instruction encoding table, printed once
- Per program: C source, assembly, hand-translation table (checked against the assembler)
- STEP 00: RAM right after the manual load
- Every step: one line per clock tick (FETCH, DECODE, EXECUTE), then
  CPU SPR (PC IR MAR MDR Z), GPR (R0-R3), ALU (op, inputs, output), clock, bus, and
  all 64 RAM words (address, hex, binary, ASCII, decoded instruction or data label)
- '*' marks anything that changed this step; '>' marks the instruction executed
- One RESULT line per program with the expected value and PASS or FAIL

Program Layout demonstration:
- Recursive factorial is translated from C to the custom assembly language.
- The executable is manually loaded as binary words.
- CODE/TEXT, STATIC DATA, HEAP, and STACK are printed after loading, at every
  recursive call, after returns, and at the final state.
- CALL pushes the return PC; PUSH/POP use the stack; RET restores the PC.

Clean submission ZIP (run this from the project directory):
  COPYFILE_DISABLE=1 zip -r -X cpu_project.zip \
    *.c *.h Makefile README.txt

Do not include the generated executable, .git, __MACOSX, or Mac metadata files
in the submission ZIP. The executable is recreated by running make.
