# Integer arithmetic v0.1

INT8 and INT32 are signed two’s-complement values. The queue uses unsigned dimensions and addresses. A word represents four bytes, least significant byte first.

For each output element, GEMM multiplies signed bytes exactly and sums the products modulo 2³². Interpret the low 32 bits as signed. ADD applies the same wraparound to the sum of a matrix element and its column bias. Neither operation saturates.

REQUANT computes the nearest integer to the signed input divided by 2 raised to the shift. Resolve exact halfway cases toward the even integer. Clamp the rounded value to [−128, 127]. A zero shift only clamps. There is no zero point.

| Input | Shift | Rounded | Output |
|---:|---:|---:|---:|
| −7 | 1 | −4 | −4 |
| −5 | 1 | −2 | −2 |
| 1 | 1 | 0 | 0 |
| 255 | 1 | 128 | 127 |
| −2147483648 | 31 | −1 | −1 |

The Python reference uses unbounded products, modular reduction and floor division. C++ accumulates in unsigned words and rounds the absolute magnitude. These different formulations allow differential checks on negative ties and extreme values.

## Future formats

Prioritize packed INT4 weights, BF16 computation and FP32 accumulation. Evaluate FP16 and FP8 E4M3, then FP8 E5M2. FP4, INT2 and ternary weights remain research topics. Each extension needs an encoding, packing order, accumulator precision, rounding and overflow rules, and tests for exceptional values including subnormals, infinities and NaNs where applicable. No existing opcode implies a floating-point rate or format.
