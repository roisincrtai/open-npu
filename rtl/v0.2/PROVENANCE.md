# CPU and integer units

Open-NPU contributors, v0.2. Covers rv32.sv, mac.sv and requant.sv.
Original direct-decode implementation based on the public [RISC-V I, M and Zicsr specifications](https://docs.riscv.org/reference/isa/unpriv/) and the project integer equations. No external RTL, IP or primitives. A single-cycle, ready-gated CPU is used for bring-up. It supports direct machine traps with mtvec, mepc, mcause and mscratch. General registers other than x0 have unspecified power-on values in hardware. Initialize before use. No interrupts, privilege transitions or timing guarantees.

Run `make cpu` with C++17 and Python 3.10+ for the in-tree compiler and directed CPU tests in verification/emulator/cpu.cpp. Exhaustive signed-byte products and directed rounding checks run there too. No independent hardware review or full ISA compliance certification has been performed.
