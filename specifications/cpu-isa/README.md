# RISC-V control plane

The initial CPU target is RV32IM with Zicsr, machine mode, little-endian data and local scratchpad memory. For a future pipelined version, evaluate a five-stage in-order pipeline covering fetch, decode, execute, memory and writeback. Caches and virtual memory are outside the first target. Use the published [unprivileged](https://docs.riscv.org/reference/isa/unpriv/) and [privileged](https://docs.riscv.org/reference/isa/priv/) specifications as references for independent RTL and tests. Freeze the ISA revision, CSR subset, reset vector, interrupt map and trap behavior before CPU verification.

The management CPU boots firmware, validates host submissions, assigns clusters and handles faults. A smaller cluster configuration sequences local work and signals completion. The design reserves tensor operations for the [NPU queue](../npu-isa/README.md). CPU instruction retirement need not wait for each multiply.

A future transport should publish completed descriptors before notifying the device, transfer buffer ownership to the accelerator and return ownership after completion. The v0.1 file interface represents one such submission. The clocked emulator implements a single-cycle ready-gated CPU with direct synchronous traps and four machine CSRs. Its monitor writes address 0 and reads idle at address 4. Interrupts remain pending.

If address space or multicore synchronization becomes limiting, evaluate RV64IMAC with Zicsr, 32 KiB instruction and data caches, supervisor mode and optional Sv39. Measure firmware and scheduling costs before increasing issue width.
