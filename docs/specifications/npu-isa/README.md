# OpenNPU tensor command ISA

A submission is a nonempty sequence of 32-byte descriptors. Each descriptor holds eight unsigned little-endian 32-bit words. Its position in the file gives its zero-based command index. End of file terminates the queue.

| Byte offset | 0 | 4 | 8 | 12 | 16 | 20 | 24 | 28 |
|---|---|---|---|---|---|---|---|---|
| Field | opcode | dst | a | b | m | n | k | shift |

All addresses are byte offsets. All used lengths and dimensions must be positive. Unused fields must be zero. Layouts are packed row-major with no leading padding inside a tensor. The table lists every field in wire order after the opcode.

| Opcode | dst | a | b | m | n | k | shift |
|---|---|---|---|---|---|---|---|
| 1 LOAD | local | host | 0 | bytes | 0 | 0 | 0 |
| 2 STORE | host | local | 0 | bytes | 0 | 0 | 0 |
| 3 GEMM | INT32 output | INT8 left | INT8 right | rows | columns | inner | 0 |
| 4 ADD | INT32 output | INT32 matrix | INT32 bias | rows | columns | 0 | 0 |
| 5 REQUANT | INT8 output | INT32 input | 0 | elements | 0 | 0 | 0–31 |
| 6 DOT | 64-bit sum | packed A | packed B | words | 0 | 0 | 0 |
| 7 SEND | 0 | local | 0 | bytes | 0 | 0 | 0 |
| 8 RECEIVE | 0 | local | 0 | bytes | 0 | 0 | 0 |
| 9 WDOT | 64-bit slot | A | B | elements | format | 0 | 0 |

LOAD and STORE copy consecutive bytes. Compute commands address local memory only.

- GEMM multiplies an M × K matrix by a K × N matrix, overwriting M × N words. The reduction starts at zero.
- ADD broadcasts N bias words over M rows. Exact in-place update with dst equal to a is allowed.
- REQUANT converts M consecutive words to M bytes with a shared shift.

See [arithmetic](../arithmetic/README.md) for numerical semantics and [memory](../memory-model/README.md) for validation, ordering and faults.

DOT multiplies pairs of 32-bit words in the [compiled packing](../../../tools/products/README.md) and reduces their elements modulo 2⁶⁴. Invalid ternary and INT3 codes trap. WDOT uses one little-endian 64-bit slot per input element and one output slot, aligned to four bytes. Narrow input formats occupy the low bits. Unused result bits are zero.

| WDOT format | Input | Accumulation |
|---:|---|---|
| 1 | IEEE FP16 | FP32 |
| 2 | BF16 | FP32 |
| 3 | FP32 rounded to TF32, 10 fraction bits | FP32 |
| 4 | IEEE FP32 | FP32 |
| 5 | IEEE FP64 | FP64 |
| 6 | INT64 | Modulo 2⁶⁴ |

Floating reductions start from positive zero. Each step rounds the fused product and sum once to nearest, ties to even. NaNs become positive canonical quiet NaNs. Floating exception flags are absent. The TF32 input layout follows [NVIDIA’s description](https://www.nvidia.com/content/dam/en-zz/Solutions/Data-Center/nvidia-ampere-architecture-whitepaper.pdf#page=27). The arithmetic tests check OpenNPU rounding, without a claim of NVIDIA bitwise equivalence.

SEND and RECEIVE transfer a positive multiple of four bytes to or from the peer pins. Hold the peer IDs and transmit width constant until completion. The receiver checks the header and sequence before presenting any payload bytes. Reset both endpoints together before a new queue. The single-device PCI client rejects these two commands because it has no attached peer.

## Example

The demo submits these words in decimal. The 20 operand bytes and 12 bias bytes occupy the first 32 scratchpad bytes. Six accumulator words end just before byte 56.

```text
1  0  0  0 32 0 0 0
3 32  0  8  2 3 4 0
4 32 32 20  2 3 0 0
5 56 32  0  6 0 0 1
2  0 56  0  6 0 0 0
```
