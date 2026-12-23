# Feasibility study

## Process scenarios

Run `make silicon` or open **Process projections** in the separate Design app. The input file records actual RTL cycles. Each scenario estimates accelerator service time in ms as cycles divided by GHz × 1,000,000. For equally sized synchronous training shards we use the busiest slot, excluding CPU updates and synchronization. The ±25% clock sweep shows how sensitive the estimate is to achievable frequency.

| Scenario | Assumed clock | Assumed bandwidth | 8 × 8 INT8 peak | 64 × 128 × 128 GEMM |
|---|---:|---:|---:|---:|
| 7 nm | 0.8 GHz | 2 TB/s | 102.4 GOPS | 430.25 µs |
| 4 nm | 1.2 GHz | 3.2 TB/s | 153.6 GOPS | 286.83 µs |

The 344,201-cycle GEMM includes scratchpad operations and serial data movement. The bandwidth assumption is only used for the separate 208-array roofline. Override these hypothetical inputs with `build/silicon tools/design/studies/workloads.tsv 0.8 2 1.2 3.2`. Process names are scenario labels. [Foundry platform comparisons](https://www.tsmc.com/english/dedicatedFoundry/technology/platform_HPC_tech_advancedTech) cannot establish OpenNPU frequency. Timing, power, area and thermal verification require a target library and routed implementation.

## Hypothetical BF16 pipeline

For the unbuilt 208-cluster study, allocate 2,048 BF16 multiply-add units per cluster, half the integer lane count. Assume one dense fused multiply-add per unit and clock, counted as two operations. The result is 425,984 units and 681.5744 TFLOP/s at 800 MHz or 1,022.3616 TFLOP/s at 1.2 GHz. The four-chip totals assume independent work and no shared bottleneck. Distributed inference also depends on the fabric and partitioning.

A cold 1 × 4096 by 4096 × 4096 projection with BF16 inputs and FP32 output performs 33,554,432 operations and transfers at least 33,579,008 bytes. Its optimistic bandwidth ceiling is only 1.9985 or 3.1977 TFLOP/s. The arithmetic peak cannot predict token throughput. No BF16 MAC array has been physically implemented.

For multi-device GPT-2 and SmolLM, each operation completes when its slowest shard finishes. Sum these per-operation maxima to get 98,248,230 and 107,677,488 cycles respectively. The counter excludes loading the command banks, reset edges and all host-side synchronization.

## Historical dense arithmetic comparisons

Count multiplication and addition separately. Exclude structured sparsity. Compare only the SXM 80 GB configurations. The [A100 data sheet](https://www.nvidia.com/content/dam/en-zz/Solutions/Data-Center/a100/pdf/nvidia-a100-datasheet-us-nvidia-1758950-r4-web.pdf) lists dense rates directly. The [H100 specifications](https://www.nvidia.com/en-us/data-center/h100/) quote sparse tensor rates. The H100 column estimates dense rates by halving them, with rounding.

| Metric | A100 | H100 | Open-NPU ASIC objective |
|---|---:|---:|---:|
| FP16 or BF16 TFLOPS | 312 | ~989 | 320–1,000 |
| FP8 TFLOPS | — | 1,979 | 640–2,000 |
| INT8 TOPS | 624 | 1,979 | 640–2,000 |
| Memory GB | 80 | 80 | 80 or 160 |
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

Use the in-tree SystemVerilog compiler and emulator. The [FPGA compiler](../../fpga-compiler/README.md) supports experimental Series-7 targets. Check inferred RAM and DSP mapping, routing, achieved clock, board readback and repeatability before claiming fit. Record device, tool versions, constraints and seeds. The 64 × 64 FPGA study point requires a separate platform.

For 16 × 16 experiments, qualify Nexys Video or Genesys 2 against an open flow. Exclude vendor-generated HBM subsystems from compliant builds. Independently implemented SDRAM controllers and simulated external memory are candidates for larger experiments. High-speed interfaces, packaging, manufacturing and physical verification remain separate ASIC research problems.
