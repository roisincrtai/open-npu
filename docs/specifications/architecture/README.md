# Open-NPU architecture

Open-NPU is an independent inference processor research project. Its three intended deliverables are a public architecture and implementation, a reproducible FPGA reference system and an ASIC scaling study. Miira LLM is the primary reference workload. Explicit tensor shapes, memory transfers and arithmetic rules keep the command set reusable across models.

## Implemented chip

The [active source hierarchy](../../../rtl/README.md) contains one RV32 control core and an independent 8 × 8 INT8 array, a selectable packed dot product, a wide fused arithmetic lane, vector add, requantization, a 128 KiB scratchpad and one full-duplex peer interface. The [command set](../npu-isa/README.md) defines nine operations. A separate [evaluation top](../../../rtl/fpga/evaluation.sv) translates byte DMA into aligned 64-bit transactions.

## Proposed scale-out design

```mermaid
flowchart TD
    Host <--> Interface
    Interface <--> Management[RISC-V management CPU]
    Management --> Scheduler
    Management --> DMA
    Scheduler --> NoC
    DMA <--> NoC
    NoC <--> Cluster0[Compute cluster 0]
    NoC <--> ClusterN[Compute cluster N]
    NoC <--> SRAM[Distributed shared SRAM]
    SRAM <--> Controllers[Memory controllers]
    Controllers <--> External[External memory]
```

| Level | Planned implementation | Responsibility |
|---|---|---|
| L0 | Processing element | One signed multiply and accumulation per active cycle |
| L1 | Compute tile | Broadcast row and column operands, retain partial sums and run vector operations |
| L2 | Cluster | Local RISC-V controller, command queue, DMA and banked scratchpad |
| L3 | SoC | Host interface, management CPU, scheduler, NoC, shared SRAM and external memory |

The first proposed tile has 8 × 8 lanes. Assign each lane one output element. At each reduction step broadcast up to eight A bytes along rows and eight B bytes down columns. Mask inactive rows and columns on edge tiles. After K steps write complete INT32 results. This schedule requires up to 16 operand bytes per active step before accounting for output traffic. Bank conflicts, reuse and pipeline stalls need a timing model. A full-size cluster would group tiles into a 64 × 64 array.

The local DMA stages weights and activations. Later versions should reserve space for key/value cache blocks, add vector and reduction units for normalization, and evaluate dedicated attention, masking, exponential, reciprocal and reciprocal-square-root hardware. A programmable sequence should serve as the baseline for each specialization.

## Executable scope

The workstation model implements one queue, one local memory and one external byte array. A projection executes LOAD, GEMM, ADD, REQUANT and STORE. A single input row gives a matrix-vector workload. The C++ projection compiler rejects tiles that exceed local capacity. The runtime tiles rows and columns. The LibTorch bridge also splits the reduction. The simulator clocks the RV32 controller, assembled monitor and data path in one structural RTL hierarchy. A separate functional implementation is used only for verification.

## Milestones and acceptance evidence

| Version | Checkpoint | Evidence sought |
|---|---|---|
| 0.1 | Workstation specification and models | Reproducible command streams and agreement with independent integer math |
| 0.2 | Arithmetic RTL and RV32 control | Differential tests, instruction traces, exceptions and formal properties |
| 0.3 | INT8 tensor and vector RTL | Match reference results including tails, stalls and overflow |
| 0.4 | Minimal ECP5 SoC | Routed design, timing report and board result for a known queue |
| 0.5 | Small transformer | Per-layer agreement on fixed tokens and weights on ECP5 |
| 0.6 | Mixed precision | Bit-level rounding and exceptional-value tests on a larger FPGA |
| 0.7 | Multiple clusters | Ordering, contention, progress and traffic measurements |
| 0.8 | Compiler, runtime and Miira | Reproducible model revision, tokenizer, quantization metadata and output comparisons |
| 0.9 | ASIC feasibility | Independent tools and open PDK area, timing and power studies |
| 1.0 | Public reference | Rebuildable FPGA release with documentation and provenance |
| 2.0 / 3.0 | A100 / H100 scaling | Matched-workload inference comparisons and physical design evidence |

For Miira, first capture representative prefill and decode shapes and a small redistributable numerical fixture. Compare intermediate activations before measuring tokens per second. Publish batch size, context length, precision, accuracy loss, first-token latency, steady-state throughput and memory traffic alongside the baseline. No model-specific dimensions are assumed here.
