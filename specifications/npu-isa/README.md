# Tensor command ISA v0.1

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

LOAD and STORE copy consecutive bytes. Compute commands address local memory only.

- GEMM multiplies an M × K matrix by a K × N matrix, overwriting M × N words. The reduction starts at zero.
- ADD broadcasts N bias words over M rows. Exact in-place update with dst equal to a is allowed.
- REQUANT converts M consecutive words to M bytes with a shared shift.

See [arithmetic](../arithmetic/README.md) for numerical semantics and [memory](../memory-model/README.md) for validation, ordering and faults.

## Example

The demo submits these words in decimal. The 20 operand bytes and 12 bias bytes occupy the first 32 scratchpad bytes. Six accumulator words end just before byte 56.

```text
1  0  0  0 32 0 0 0
3 32  0  8  2 3 4 0
4 32 32 20  2 3 0 0
5 56 32  0  6 0 0 1
2  0 56  0  6 0 0 0
```
