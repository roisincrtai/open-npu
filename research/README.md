# Feasibility study

## Dense arithmetic targets

Count multiplication and addition separately. Exclude structured sparsity. Compare only the SXM 80 GB configurations. The [A100 data sheet](https://www.nvidia.com/content/dam/en-zz/Solutions/Data-Center/a100/pdf/nvidia-a100-datasheet-us-nvidia-1758950-r4-web.pdf) lists dense rates directly. The [H100 specifications](https://www.nvidia.com/en-us/data-center/h100/) quote sparse tensor rates. The H100 column estimates dense rates by halving them, with rounding.

| Metric | A100 | H100 | Open-NPU ASIC objective |
|---|---:|---:|---:|
| FP16 or BF16 TFLOPS | 312 | ~989 | 320–1,000 |
| FP8 TFLOPS | — | 1,979 | 640–2,000 |
| INT8 TOPS | 624 | 1,979 | 640–2,000 |
| Memory GB | 80 | 80 | 80–128 |
| Bandwidth TB/s | 2.039 | 3.35 | 2–4 |
| Maximum power W | 400 | 700 | below 400 |

All Open-NPU values are research objectives. Matching a peak number does not demonstrate comparable inference latency, accuracy or energy efficiency.

## Lane count and memory

Run `make study` to reproduce the following assumptions. With one INT8 multiply-accumulate per lane per cycle, peak operations per second equal twice the lane count times frequency in Hz. At 1.2 GHz, 624 TOPS requires 260,000 lanes and 1,979 TOPS requires at least 824,584.

| Design | Clusters × array | Assumed MHz | Lanes | Peak INT8 TOPS |
|---|---|---:|---:|---:|
| Micro | 1 × 8 × 8 | 100 | 64 | 0.0128 |
| Small | 1 × 16 × 16 | 150 | 256 | 0.0768 |
| FPGA | 1 × 64 × 64 | 250 | 4,096 | 2.048 |
| A | 64 × 64 × 64 | 1,200 | 262,144 | 629.1456 |
| H | 208 × 64 × 64 | 1,200 | 851,968 | 2,044.7232 |

A falls short of the proposed 640 TOPS lower bound. At the same frequency, 66 full clusters would reach 648.8064 TOPS. H slightly exceeds the nominal upper bound. Floating-point throughput requires a separate datapath study.

For cold GEMM, assume each INT8 operand is read once and the INT32 output written once. The optimistic arithmetic intensity is 2MNK / (MK + KN + 4MN) operations per byte. Bound throughput by the smaller of peak operations per second and intensity times external bandwidth. With N = K = 4096 and 4 TB/s, H is limited to about 7.99 TOPS at M = 1 and 246.38 TOPS at M = 32. Increasing M reuses weights. These are analytical examples beyond the v0.1 scratchpad size. Tiling, redundant transfers, cache residency, quantization, NoC contention and power can change the result.

## FPGA verification plan

Start with Micro on the ULX3S 85F. The [Lattice ECP5 selection guide](https://www.latticesemi.com/en/Products/FPGAandCPLD/ECP5) lists 156 multipliers, 208 18-Kbit memory blocks and about 84k LUTs for the 85 device. Budget 64 multipliers for the tensor unit, 8–16 for vector work and 0–4 for CPU arithmetic. The preliminary system estimate is 28–56k LUTs and 128–256 KiB usable scratchpad. These estimates exclude dedicated attention and full floating-point units.

Use SystemVerilog, Verilator and cocotb for simulation, SymbiYosys for properties, and Yosys, nextpnr-ecp5 and [Project Trellis](https://github.com/YosysHQ/prjtrellis) for implementation. Check inferred RAM and DSP mapping, routing, achieved clock, board readback and repeatability before claiming fit. Record device, tool versions, constraints and seeds. The 64 × 64 FPGA study point requires a separate platform.

For 16 × 16 experiments, qualify Nexys Video or Genesys 2 against an open flow. Exclude vendor-generated HBM subsystems from compliant builds. Independently implemented SDRAM controllers and simulated external memory are candidates for larger experiments. High-speed interfaces, packaging, manufacturing and physical verification remain separate ASIC research problems.
