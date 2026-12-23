# Memory and execution

Run `build/npu-emu QUEUE HOST_IN HOST_OUT` with three distinct file paths. QUEUE contains [descriptors](../npu-isa/README.md). HOST_IN is a raw byte image defining the entire host address range. HOST_OUT receives the entire final image on successful execution, including unchanged bytes. The emulator initializes 131,072 local bytes to zero. Physical SRAM startup contents are unspecified. Write every operand before reading it. Host offset zero and local offset zero refer to separate storage. Queue bytes are immutable and outside both address spaces.

Commands execute in submission order. All writes by one command are visible to the next, including STORE followed by LOAD. The host cannot concurrently modify inputs. The workstation model has no speculative reads, cache coherence or partial completion protocol.

## Validation

1. Reject an empty queue or a length that is not a multiple of 32.
2. Before each command writes, validate the opcode, reserved fields, dimensions and shift.
3. For each operand with byte offset P, element width W and element count C, require P divisible by W and the entire half-open interval [P, P + W × C) inside its address space. Compute bounds without integer wrap. DMA uses W = 1.
4. Read-only operands may overlap. The destination must be disjoint from all sources, except ADD may overwrite its matrix at the exact same base. Even in that case the bias must be disjoint from the destination.

An invalid command stops execution with a nonzero exit code and a diagnostic on standard error. Invalid queue length fails before execution. On either validation failure the simulator leaves the output path untouched. File I/O failures also return nonzero.
