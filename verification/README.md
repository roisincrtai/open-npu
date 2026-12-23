# Verification record

Run `make -j4 test` from the repository root. Tests fail on an exception, failed assertion, output disagreement or nonzero runner status. The native tests force assertions on. Use `make functional` for the C++ differential and compiler checks. The milestone tags identify tested emulator snapshots. The original physical roadmap remains a set of acceptance goals.

| Milestone | Evidence reproduced locally | Outstanding |
|---|---|---|
| v0.1 | Mathematical reference, queue simulator, scaling | Hardware |
| v0.2 | Integer units, control, stalls and exception tests | Formal proof, full ISA conformance |
| v0.3 | All partial shapes, 69,632 partial sums | Routed tile timing |
| v0.4 | Polling firmware, descriptor validation and DMA | External memory controller |
| v0.5 | Synthetic causal transformer layer comparisons | Whole-model deployment |
| v0.6 | Six packed arithmetic builds and 393,216 cast cases | Integrate variants into the full queue |
| v0.7 | 240 direct directions, 192 contended frames and two-device output gathering | Electrical SerDes validation |
| v0.8 | Five Miira-shaped projections, 19 submissions, 6,088,525 modeled cycles | Trained checkpoint, accuracy and token rate |
| v0.9 | Area, energy and timing budgets | Physical design and power analysis |
| v1.0 | ULX3S structural RTL known answer, corruption and reset, 207 cycles each | Independent FPGA physical flow and board |

The initial verification environment used Apple silicon, Apple Clang 21, and Swift 6.4. No external EDA tool executed the design. The Swift UI and CLI share the same Make targets. The compiler accepts a documented subset and is itself under test. Passing simulations provide no silicon guarantees.

## Model verification

`make models` runs all three deterministic fixtures. ViT consumes four 2 × 2 image patches plus a class token. GPT-2 uses four tokens and a causal mask. Both use a reduced two-head block with width eight, pre-normalization, a 32-channel GELU feed-forward layer and synthetic weights. At each projection the emulator executes the INT8 tensor and vector commands. Host code handles normalization, softmax, activation and residuals. Frozen vectors cross-checked against the original independent reference cover attention context, residuals, normalized output and logits. The [Miira XS test](../miira/README.md) verifies real projection shapes and streaming state continuity. These checks cover arithmetic and data movement without claiming trained-model quality.

## Architecture studies and trained inference

v2.0 and v3.0 check a 64-cluster and 208-cluster scheduler, respectively, against an independent closed form across six matrix shapes. v3.0 also checks striped burst service and aliasing. Both studies remain analytical comparisons against published GPU bounds.

For the full suite including the trained PyTorch run, prepare `make torch-env` and `make llm-data`, then use `make -j4 full-test`. See [the PyTorch backend](../pytorch/backend/README.md) for the exact checkpoint, fallback behavior, quantization and measurements. Core verification remains independent of PyTorch and its model files.

## v3.0 execution evidence

The assembler builds a four-instruction ROM. The in-tree Verilog compiler translates the structural SoC. The identical top is used by the board fixture, the direct backend and the guest RTL daemon. Mutation tests check 2 × 3 at 97 cycles, subtraction at −6, and a one-instruction firmware delay at 98 cycles. The UART test clocks each serial bit and checks all 256 byte values.

The ARM64 guest enumerated 16 PCI devices with ID f1ed:4e51. The generic Linux driver read OpenNPU and Micro-16 from each. Each rejected a malformed request and completed the next job in 97 cycles. A separate boot used f1ed:4e50 and Micro-INT8. Device 15 ran the trained workload and a loaded TorchScript fixture. Eight server processes sharing those slots exercised 960 direct pairs and 128 switched deliveries. This is one Linux VM. The local cluster test is included in full-test. The guest-dependent checks run separately.
