# Clocked emulator

`make soc` builds and verifies the single-cluster system. Use `build/npu-emu QUEUE INPUT OUTPUT [STALL_PERIOD [TRACE.csv]]` on v0.1 files. Set the period to zero for no pauses or at least two to withhold ready every Nth cycle. The trace records cycle, CPU PC, descriptor index, sequencer state, ready and completion.

The npu_soc RTL connects the compiled units. C++ drives external ports and clock edges. Each edge advances the CPU, queue and memory in lockstep. The four-instruction monitor writes the doorbell at address zero, polls word 4 for idle and loops. A trusted host validates the whole queue before launch. Registers hold operands stable through completion. State numbers are documented in sequencer.sv. A reduction step gathers eight row and eight column bytes over 16 cycles, broadcasts to 64 lanes and drains only valid words. Stalls suppress writes, arithmetic and counters. The model uses zero-filled local memory, combinational reads and one byte per active DMA cycle.

Clock counts describe this implementation only. The board and queue simulator share the same SoC. Physical FPGA integration, RAM inference, CPU timing, routing and board readback remain separate work.
