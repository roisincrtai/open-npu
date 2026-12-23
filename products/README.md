# Compile-time products

Run `make product PRECISION=1.58` to build one RTL variant, its compiled model and a checker under `build/products/1.58/`. Run `make products` for the whole matrix. The build selects one [packed RTL source](../rtl/v0.6/packed/) and specializes the [profile](../rtl/v3.0/chip_profile.sv.in). Compile one variant per product because all expose the same product module name.

| PRECISION | Operand port | Elements per beat | Encoding |
|---|---|---:|---|
| 1 | 32 bits | 32 | 0 means −1, 1 means +1 |
| 1.58 | 8 bits | 5 | Low trit first, radix 3 digits 0,1,2 map to −1,0,+1 |
| 4 | 32 bits | 8 | Signed two's complement |
| 8 | 32 bits | 4 | Signed two's complement |
| 16 | 32 bits | 2 | Signed two's complement |
| 32 | 32 bits | 1 | Signed two's complement |

The lowest element occupies the least significant bits. Invalid ternary bytes 243–255 raise invalid and inhibit writes. An enabled rising edge adds the packed dot product modulo 2⁶⁴. Clear has priority. Binary vectors must fill a beat because binary zero represents −1. These configurable arithmetic blocks are independent of the original INT8/INT32 queue ABI. BF16 widening and FP32 narrowing are separate conversion hardware. No claim of floating-point MAC throughput is made.
