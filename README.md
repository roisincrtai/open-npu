<picture>
  <source media="(prefers-color-scheme: dark)" srcset="brand/OpenNPU-dark.svg">
  <img src="brand/OpenNPU.svg" alt="OpenNPU" width="410">
</picture>

We launched this project to challenge the rise of an **AI oligarchy** dominated by NVIDIA and Anthropic. Our mission is to democratize AI computing by developing an open-source NPU/GPU, with the initial goal of rivaling NVIDIA’s H200 GPU, Huawei’s Ascend NPUs, and Google’s TPUs.

**OpenNPU is a RISC-V–controlled neural processor designed in SystemVerilog.** The [chip RTL](rtl/v3.0/chip.sv) connects a 256-entry command store to an [8 × 8 INT8 array, vector datapath and 128 KiB scratchpad](rtl/v1.0/npu_soc.sv). The [hardware source map](rtl/README.md) covers the processor, arithmetic units and interconnect. FPGA and ASIC verification remain pending.

The [non-commercial licenses](LICENSE.md) make this release source-available.

## Build and verify

Use Make, C++17, Git and POSIX shell utilities. GitHub SSH access to the pinned Miira repository is needed for full verification. The build uses no third-party EDA tools or IP cores.

```sh
git clone git@github.com:roisincrtai/open-npu.git
cd open-npu
make submodules
make firmware compile
make -j4 test
```


## Run a trained language model

The [C++ PyTorch integration](pytorch/backend/README.md) lowers supported LibTorch graph operations to INT8. `opennpu-sim` clocks the compiled SystemVerilog with assembled RV32 firmware. `opennpu` submits the same commands to the [Linux PCI driver](driver/linux/README.md). Other operations stay on the host. The chip path requires a compatible device.

```sh
make torch-env
make llm-data
make -j4 full-test
```

The setup target downloads standalone LibTorch for Apple silicon. On Linux set `LIBTORCH` to a native installation. The checkpoint target verifies the pinned TinyStories-1M weights. Both the local and guest runs generated the same three tokens as greedy CPU inference, in 39,158,459 device cycles each. This measures the accelerated operations only.

## Linux end-to-end results

The [guest setup](simulator/src/Scriptable-MacVM/endpoint/README.md) uses one logged-in Ubuntu ARM64 VM. The [Linux test instructions](tests/pytorch/README.md) reproduce the training and inference runs. The following captures show the actual Scriptable MacVM console.

### Four PCI accelerators

Linux enumerated four tiny-2G devices with 8 GB total simulated HBM. Each completed a matrix job after an intentionally rejected command. The device ID comes from the [experimental lab range](https://www.qemu.org/docs/master/specs/pci-ids.html). Production hardware needs an assigned ID.

![Linux lspci and opennpu-stats listing all four accelerators](docs/screenshots/linux-lspci.png)

[PCI command and recovery checks on all four devices](docs/screenshots/linux-pci.png)

On Linux, use `sudo opennpu-stats` for the [driver inventory](driver/linux/README.md) or `sudo opennpu-stats --watch` for live counts. Install with `sudo make -f driver/linux/guest.mk install-stats`.

### CIFAR-10 training

A 48 → 16 → 10 MLP trained for one epoch on 50,000 examples. Each of four devices completed 3,910 matrix submissions, including forward and gradient products. Linux reduced the gradients and updated the FP32 weights. Test accuracy on 10,000 images rose from **9.49% to 35.52%** and cross-entropy fell from **2.6051 to 1.8195**.

![Four-device CIFAR-10 training and Linux driver counters before and after the epoch](docs/screenshots/linux-stats.png)

The [first run](docs/screenshots/linux-training.png) and the repeated run above produced the same metrics. Device 0 handled 628 additional evaluation submissions. All four driver error counters stayed at zero.

### GPT-2 and SmolLM inference

Each model split its linear projections by output column and attention by head across **four PCI devices**. For the prompt “Hello world”, GPT-2 predicted the same comma as FP32. SmolLM chose a different token. Both produced finite logits with cosine similarity above 0.90.

| Model | Logical products | PCI jobs | Aggregate RTL cycles | Logit cosine | INT8 / FP32 token IDs |
|---|---:|---:|---:|---:|---|
| GPT-2 124M | 337 | 3,000 | 392,990,592 | 0.999895 | 11 / 11 |
| SmolLM 135M | 751 | 5,148 | 430,450,752 | 0.951718 | 17 / 1715 |

![GPT-2 on four NPUs with 750 jobs per device](docs/screenshots/linux-gpt2.png)

![SmolLM on four NPUs with per-slot jobs and cycles](docs/screenshots/linux-smollm.png)

## Simulator

On macOS run `make simulator-ui` and `open build/Open-NPU.app`. [Chip specifications](simulator/README.md) control the compiled artifact. The profiler shows cycles per job. The open-switch panel exercises 1–16 chips per logical server with full-mesh open-link and up to eight simulated servers. Standard HBM is 80 or 160 GB per chip. Tiny 2 GB and 8 GB profiles are for VM tests only.

![OpenNPU Simulator connected to the four PCI devices after training and evaluation](docs/screenshots/simulator.png)

## Performance projections

`make silicon` converts measured device cycles into service times under [two hypothetical clock assumptions](research/README.md). These are idealized accelerator-only times. They exclude CPU work, PCI overhead, synchronization and external memory waits beyond the simulated interface. The process labels do not establish achievable clocks.

| Workload | 7 nm at 0.8 GHz | 4 nm at 1.2 GHz |
|---|---:|---:|
| Four-device SGD, busiest slot | 20.87 ms | 13.91 ms |
| GPT-2, single device | 490.94 ms | 327.29 ms |
| SmolLM, single device | 537.28 ms | 358.18 ms |

## Separate tools and CLI

Run `make ui` for all six apps or build just one. Keep the apps in the build directory for project-relative compilation. Each tool has its own entry point. The PyTorch backend is a C++ library.

| Build target | App in build/ | Purpose |
|---|---|---|
| simulator-ui | Open-NPU.app | Live statistics, profiler, chip specifications, open-switch |
| compiler-ui | Compiler.app | Verilog, firmware ROM and precision builds |
| verification-ui | Verification.app | Core and full verification |
| test-ui | Tests.app | PCI, sockets and numerical tests |
| fpga-ui | FPGA.app | Board self-test and [UART transfers](rtl/v3.0/TRANSFER.md) |
| design-ui | Design.app | ASIC budgets and clock scenarios |

```sh
build/npu --help
build/npu verify
build/npu full-test
build/npu compile rtl/v0.2/mac.sv > build/mac.hpp
build/npu products 1.58
build/npu fpga
```

## Experiments

| Make target | What it checks |
|---|---|
| `firmware` | Assemble the RV32 monitor into the instruction ROM |
| `compile` | [Verilog compiler](verilog/README.md) builds a native chip object and verification headers |
| `cpu`, `tile` | RV32 arithmetic, stalls, traps, 65,536 signed byte products and 64 tile shapes |
| `demo`, `soc` | [Verification reference](verification/reference/cpp/main.cpp) and [clocked emulator](emulator/README.md) compare output bytes under backpressure |
| `transformer` | Six quantized projections with host attention, residuals and ReLU |
| `products` | [Six compile-time arithmetic variants](products/README.md) and BF16/FP32 conversions, separate from the INT8 command ABI |
| `network` | [Switchless open-link](open-link/README.md) within each 16-NPU node and [open-switch](open-switch/README.md) between nodes |
| `models` | Reduced ViT and GPT-2 blocks plus the [Miira XS mixer fixture](miira/README.md) with pinned tokenizer and config, deterministic synthetic weights and a host recurrence |
| `budget`, `study`, `a100`, `h100` | [ASIC bounds](asic/README.md) and [scaling assumptions](research/README.md) |
| `fpga` | [ULX3S RTL](fpga/README.md) with a known answer, error injection and reset recovery |

## Architecture and provenance

The [architecture](specifications/architecture/README.md) separates the [RISC-V control plane](specifications/cpu-isa/README.md) from the [tensor command ISA](specifications/npu-isa/README.md). The [arithmetic](specifications/arithmetic/README.md) and [memory](specifications/memory-model/README.md) specifications define the reference ABI. The [verification record](verification/README.md) distinguishes emulator evidence from pending hardware milestones.

RTL lives under the version that introduced it. Later designs reuse prior units. Each package includes a provenance record. See [contribution rules](CONTRIBUTING.md) and the [brand assets](brand/OpenNPU.svg).
