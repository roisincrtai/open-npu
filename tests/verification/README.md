# Verification record

Run `make -j4 test` from the repository root. Tests fail on an exception, failed assertion, output disagreement or nonzero runner status. The native tests force assertions on. Use `make functional` for the C++ differential and compiler checks. The milestone tags identify tested emulator snapshots. The original physical roadmap remains a set of acceptance goals.

| Milestone | Evidence reproduced locally | Outstanding |
|---|---|---|
| v0.1 | Mathematical reference, queue simulator, scaling | Hardware |
| v0.2 | Integer units, control, stalls and exception tests | Formal proof, full ISA conformance |
| v0.3 | All partial shapes, 69,632 partial sums | Routed tile timing |
| v0.4 | Polling firmware, descriptor validation and DMA | External memory controller |
| v0.5 | Synthetic causal transformer layer comparisons | Whole-model deployment |
| v0.6 | Six packed arithmetic builds and 393,216 cast cases | Packed DOT integrated in the current queue |
| v0.7 | 240 direct directions, 192 contended frames and two-device output gathering | Electrical SerDes validation |
| v0.8 | Five Miira-shaped projections, 19 submissions, 6,088,525 modeled cycles | Trained checkpoint, accuracy and token rate |
| v0.9 | Area, energy and timing budgets | Physical design and power analysis |
| v1.0 | ULX3S structural RTL known answer, corruption and reset, 207 cycles each | Independent FPGA physical flow and board |

The initial verification environment used Apple silicon, Apple Clang 21, and Swift 6.4. No external EDA tool executed the design. The Swift UI and CLI share the same Make targets. The compiler accepts a documented subset and is itself under test. Passing simulations provide no silicon guarantees.

## Model verification

`make models` runs all three deterministic fixtures. ViT consumes four 2 × 2 image patches plus a class token. GPT-2 uses four tokens and a causal mask. Both use a reduced two-head block with width eight, pre-normalization, a 32-channel GELU feed-forward layer and synthetic weights. At each projection the emulator executes the INT8 tensor and vector commands. Host code handles normalization, softmax, activation and residuals. Frozen vectors cross-checked against the original independent reference cover attention context, residuals, normalized output and logits. The [Miira XS test](../workloads/miira/README.md) verifies real projection shapes and streaming state continuity. These checks cover arithmetic and data movement without claiming trained-model quality.

## Architecture studies and trained inference

v2.0 and v3.0 check a 64-cluster and 208-cluster scheduler, respectively, against an independent closed form across six matrix shapes. v3.0 also checks striped burst service and aliasing. Both studies remain analytical comparisons against published GPU bounds.

For the full suite including the trained PyTorch run, prepare `make torch-env` and `make llm-data`, then use `make -j4 full-test`. See [the PyTorch backend](../../pytorch/backend/README.md) for the exact checkpoint, fallback behavior, quantization and measurements. Core verification remains independent of PyTorch and its model files.

## Execution with synchronous scratch memory

The assembler builds a four-instruction ROM. The in-tree Verilog compiler translates the structural SoC. The identical top is used by the board fixture, the direct backend and the macOS hardware provider. Mutation tests check 2 × 3 at 117 cycles, subtraction at −6, and a one-instruction firmware delay at 118 cycles. The UART test clocks each serial bit and checks all 256 byte values.

The ARM64 guest enumerated four native 1af4:10f0 PCI accelerators, each with a tiny-2G profile. Each rejected a malformed request and completed the next job in 117 cycles. The driver contains no simulator code or socket. The Scriptable MacVM plugin and RTL workers run on macOS. The full host suite runs a separate two-server, two-chip-per-server routing test. There was one Linux VM in the hardware test.

The [Linux workloads](../pytorch/README.md) cover CIFAR-10 SGD, GPT-2 and SmolLM. The four-device run used 3,910 training jobs per device. The final held-out loss was 1.8195 and top-1 accuracy was 35.52%. With the prompt “Hello world”, GPT-2 picked the same token as FP32 with logit cosine 0.999895. SmolLM had cosine 0.951718 with a different greedy token. These are one-step checks, without a claim about model-wide accuracy. TinyStories generated three matching tokens in a separate run.

Run `make artifact-test` to compile seven packed profiles from their Verilog and firmware sources. The default probe completed in 117 cycles. With a 250 mW cap, two modeled cores at 250 mW each and a ternary packed lane the probe took 185 cycles. The stale configuration check and a registered PCI ID were rejected. The test checks the actual generated readiness signal, with no foundry power calibration.

The [chip command store](../../rtl/core/chip.sv) contains 256 entries and performance counters. `make command-store` checks a full submission, sealed writes, overflow rejection, reset, stalls, and command completion. `make oncc-device-test` compiles kernels with external tools absent from `PATH` and runs the queues against the compiled RTL. `make oncc-test` also checks native object encoding, executes the host launcher and drives the compiled FPGA UART and AXI interfaces. `make operator-test` compares 17 graph patterns with LibTorch. The same test ran on each of four PCI functions, for 68 successful operator checks. The [coverage inventory](../../pytorch/backend/README.md) records remaining gaps.

The [Linux captures](../../README.md#linux-end-to-end-results) show four-way PCI training and inference. The CNN and tiny ViT each used 4,096 training and 1,024 held-out images. Their respective held-out accuracies were 20.70% and 19.14%. GPT-2 and SmolLM each split every projection and attention operation across four devices. The measured critical paths were 160,609,550 and 175,869,648 cycles.

The rack has one PCIe open-switch with eight root partitions at maximum width. The tests cover all 14,336 cross-node routes, 86,016 malformed writes, seven competing ingress ports and 192 ordered transactions under backpressure. Intra-node tests cover 1,024 digital SerDes frames and 240 directed paths in a 16-chip mesh. A separate eight-process run used 960 direct pairs and routed 128 posted writes. This is transaction-level verification. The physical links and multiple independent guest roots remain unverified.

## FPGA datapath checks

The current FPGA build uses a registered [command bank](../../rtl/control/command_bank.sv), [scratchpad](../../rtl/fpga/scratch_bram.sv) and [serial staging RAM](../../rtl/fpga/staging_ram.sv). `make command-store` checks the DMA address of each retired entry through the last row of a full queue. The original v1.0 timing above applies to the earlier memory interface.

| Target | Checked result |
|---|---|
| `make fpga` | 295 ticks per self-test, with a corrupted result between two successful runs |
| `make pcie-test` | 119 ticks for the banked PCIe GEMM and correct signed DOT readback |
| `make axi-test` | Fused projection in 224 ticks under the test's channel delays, plus rejected read, write and framing errors |
| `make oncc-fpga-test` | The generated image reaches the board via UART and returns signed bytes 6 and −2 |

These timings reflect the selected clocked designs and stimulus. Physical measurements are pending.

## Integrated chip tests

`make release-test` runs the host suite, coverage inventory, native UI checks and PCI recovery on the visible, provisioned test VM. The [Linux training and inference suite](../pytorch/README.md) runs separately inside the guest. Use `sh simulator/src/Scriptable-MacVM/endpoint/hardware.sh tiny-2G dot8` there to check all six WDOT modes and packed INT8 on every slot.

`make fpga-eval` includes the serial board, peer, rack, BAR, memory and DMA tests. `make fma-test` checks both compiler outputs against independent arithmetic, including an FP64 cancellation regression. `make products` tests 65,536 pairs per packed variant through both compiler outputs. The [source map](../../rtl/README.md) describes the scope of each top.
