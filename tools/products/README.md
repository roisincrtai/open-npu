# Compile-time products

Run `make product PRECISION=1.58` to build one RTL variant, its compiled model and a checker under `build/products/1.58/`. Run `make products` for the whole matrix. The build selects one [packed RTL source](../../rtl/compute/packed/) and specializes the [profile](../../rtl/core/chip_profile.sv.in). Compile one variant per product because all expose the same product module name.

| PRECISION | Operand port | Elements per beat | Encoding |
|---|---|---:|---|
| 1 | 32 bits | 32 | 0 means −1, 1 means +1 |
| 1.58 | 32 bits | 5 | Low trit first, radix 3 digits 0,1,2 map to −1,0,+1 |
| 3 | 32 bits | 10 | Signed two’s complement, top two bits reserved as zero |
| 4 | 32 bits | 8 | Signed two's complement |
| 8 | 32 bits | 4 | Signed two's complement |
| 16 | 32 bits | 2 | Signed two's complement |
| 32 | 32 bits | 1 | Signed two's complement |

The lowest element occupies the least significant bits. Ternary words above 242 raise invalid and inhibit writes. An enabled rising edge adds the packed dot product modulo 2⁶⁴. Clear has priority. Binary vectors must fill a beat because binary zero represents −1. The queue selects this circuit with DOT. GEMM retains its 8 × 8 INT8 array. WDOT selects a separate lane at execution time for FP16, BF16, TF32, FP32, FP64 or INT64. See the [descriptor encoding](../../docs/specifications/npu-isa/README.md) and [wide arithmetic](../../rtl/compute/fp/fma.sv).

For serial FPGA products use `make fpga-product FPGA_DESIGN=board4 NPU_CORES=2 NPU_THREADS=2 NPU_PRECISION=4`. This compiles [core instances](../../rtl/fpga/core_instance.sv.in) and [staging banks](../../rtl/fpga/context_bank.sv.in) into the netlist. The [FPGA compiler guide](../fpga-compiler/README.md) covers mapping and the limits of each top. The simulator worker executes one compute engine per queue. Its profile settings for cores and threads affect scheduling and power gating independently of serial board replication.
