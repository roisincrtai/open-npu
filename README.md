<picture>
  <source media="(prefers-color-scheme: dark)" srcset="docs/brand/OpenNPU-dark.svg">
  <img src="docs/brand/OpenNPU.svg" alt="OpenNPU" width="410">
</picture>

We launched this project to challenge the rise of an **AI oligarchy** dominated by NVIDIA and Anthropic. Our mission is to democratize AI computing by developing an open-source NPU/GPU, with the initial goal of rivaling NVIDIA’s H200 GPU, Huawei’s Ascend NPUs, and Google’s TPUs.

**OpenNPU is a neural processor designed in SystemVerilog.** The [chip top](rtl/opennpu.sv) connects a 256-entry command store, an [8 × 8 INT8 array](rtl/core/npu_soc.sv), [packed integer](rtl/compute/packed_dot.sv) and [wide arithmetic](rtl/compute/fp/wide_dot.sv) lanes, a 128 KiB scratchpad and a full-duplex peer interface. A separate RV32 CPU controls issue and completion. The tensor engines execute the arithmetic.

Within a node, [open-link](simulator/open-link/README.md) connects up to 16 NPUs in a switchless full mesh with digital SerDes pairs. One PCIe [open-switch](simulator/open-switch/README.md) connects 2–8 nodes in a rack. The [hardware source map](rtl/README.md) covers the processor, arithmetic units and interconnect. FPGA and ASIC verification remain pending.

[Read the v3.0 technical report (PDF)](latex/techreport/OpenNPU.pdf) or see the [current FPGA implementation](rtl/README.md#fpga-implementation).

The [non-commercial licenses](LICENSE.md) make this release source-available.

## Repository map

| Area | Contents |
|---|---|
| [rtl](rtl/) and [firmware](firmware/) | Chip, interconnect, FPGA tops and RV32 monitor |
| [verilog](verilog/) and [oncc](oncc/) | Hardware compiler and native operator compiler |
| [simulator](simulator/) | Clocked execution, node and rack connections, MacVM endpoint and Swift app |
| [driver](driver/) and [pytorch](pytorch/) | Linux PCI driver and LibTorch backends |
| [tools](tools/) | Product builds, [FPGA compiler](tools/fpga-compiler/README.md), FPGA transfer, hardware statistics, design studies and shared app infrastructure |
| [tests](tests/) | RTL, compiler, PyTorch, workload and verification suites |
| [docs](docs/) and [latex](latex/techreport/) | Specifications, diagrams, console captures, artwork and report |
| [submodules](submodules/) | Pinned dependencies |

## Build and verify

Build with Make, C11, C++17 and Git. The build uses no third-party EDA tools or IP cores.

```sh
git clone git@github.com:roisincrtai/open-npu.git
cd open-npu
make submodules
make firmware compile
make -j4 test
```
The [oncc operator compiler](oncc/README.md) emits native ARM64 and x86-64 launch objects, assembly, device queues and serial FPGA images directly. Run `make oncc-test` to exercise all four output modes. The [RTL compiler](verilog/README.md) builds the hardware from SystemVerilog and the assembled RV32 monitor.

## Run a trained language model

The [C++ PyTorch integration](pytorch/backend/README.md) lowers supported LibTorch graph operations to INT8. `opennpu-sim` clocks the compiled SystemVerilog with assembled RV32 firmware. `opennpu` submits the same commands to the [Linux PCI driver](driver/linux/README.md). Other operations stay on the host. The chip path requires a compatible device.

```sh
make torch-env
make llm-data
make -j4 full-test
```

The setup target downloads standalone LibTorch for Apple silicon. On Linux set `LIBTORCH` to a native installation. The checkpoint target verifies the pinned TinyStories-1M weights. The synchronous-memory RTL generated the same three tokens as greedy CPU inference in 64,236,471 device cycles on the host. This measures the accelerated operations only.

## Linux end-to-end results

The [guest setup](simulator/src/Scriptable-MacVM/endpoint/README.md) uses one logged-in Ubuntu ARM64 VM. The [Linux test instructions](tests/pytorch/README.md) reproduce the training and inference runs. The following captures show the actual Scriptable MacVM console.

### Four PCI accelerators

Linux enumerated four tiny-2G devices with 8 GB total simulated HBM. Each completed a matrix job after an intentionally rejected command. The device ID comes from the [experimental lab range](https://www.qemu.org/docs/master/specs/pci-ids.html). Production hardware needs an assigned ID.

![Linux lspci and opennpu-stats listing all four accelerators](docs/screenshots/linux-lspci.png)

On Linux, use `sudo opennpu-stats` for the [driver inventory](driver/linux/README.md) or `sudo opennpu-stats --watch` for live counts. Install with `sudo make -f driver/linux/guest.mk install-stats`.

### CIFAR-10 training

A 48 → 16 → 10 MLP trained for one epoch on 50,000 examples. Each of four devices completed 3,910 matrix submissions, including forward and gradient products. Linux reduced the gradients and updated the FP32 weights. Test accuracy on 10,000 images rose from **9.49% to 35.52%** and cross-entropy fell from **2.6051 to 1.8195**.

![Four-device CIFAR-10 training and cumulative Linux driver counters](docs/screenshots/linux-stats.png)

Device 0 handled 628 additional evaluation submissions. The cumulative counters include one deliberately rejected request per device from the recovery test.

The CNN and tiny vision transformer each trained on 4,096 images and ran on 1,024 held-out images. Their forward and backward passes used LibTorch autograd with matrix operations on all four NPUs.

| Model | Held-out loss | Top-1 accuracy | Jobs per device, including evaluation |
|---|---:|---:|---:|
| CNN | 2.3411 → 2.1431 | 10.35% → 20.70% | 384 |
| Tiny ViT | 2.3295 → 2.1696 | 9.28% → 19.14% | 8,448 |

![CNN training with four PCI devices](docs/screenshots/linux-cnn.png)

![Tiny ViT training with four PCI devices](docs/screenshots/linux-vit.png)

### GPT-2 and SmolLM inference

Each model split its linear projections by output column and attention by head across **four PCI devices**. For the prompt “Hello world”, GPT-2 predicted the same comma as FP32. SmolLM chose a different token. Both produced finite logits with cosine similarity above 0.90.

| Model | Logical products | PCI jobs | Aggregate RTL cycles | Logit cosine | INT8 / FP32 token IDs |
|---|---:|---:|---:|---:|---|
| GPT-2 124M | 337 | 3,000 | 642,435,848 | 0.999895 | 11 / 11 |
| SmolLM 135M | 751 | 5,148 | 703,056,672 | 0.951718 | 17 / 1715 |

![GPT-2 on four NPUs with 750 jobs per device](docs/screenshots/linux-gpt2.png)

![SmolLM on four NPUs with per-slot jobs and cycles](docs/screenshots/linux-smollm.png)

## Simulator

On macOS run `make simulator-ui` and `open build/Open-NPU.app`. [Chip specifications](simulator/README.md) control the compiled artifact. The profiler shows cycles per job. The open-switch panel models one rack with up to eight servers, each containing 1–16 chips connected by direct SerDes links. Standard HBM is 80 or 160 GB per chip. Tiny 2 GB and 8 GB profiles are for VM tests only.

## Performance projections

A proposed 208-cluster design with 2,048 BF16 fused multiply-add units per cluster would have the following dense arithmetic ceilings. Bandwidth is an assumed local HBM budget. The implemented 8 × 8 tile uses INT8. A separate wide lane handles BF16 with FP32 accumulation.

| Scenario | Dense BF16 peak per chip | HBM per chip | Four-chip aggregate peak | Aggregate local bandwidth |
|---|---:|---:|---:|---:|
| 7 nm at 0.8 GHz | 681.57 TFLOP/s | 2.0 TB/s | 2.73 PFLOP/s | 8.0 TB/s |
| 4 nm at 1.2 GHz | 1,022.36 TFLOP/s | 3.2 TB/s | 4.09 PFLOP/s | 12.8 TB/s |

### Current RTL at hypothetical clock rates

`make silicon` converts measured device cycles into service times under [two hypothetical clock assumptions](tools/design/studies/README.md). These are idealized accelerator-only times. They exclude CPU work, PCI overhead, synchronization and external memory waits beyond the simulated interface. The process labels do not establish achievable clocks.

| Workload | 7 nm at 0.8 GHz | 4 nm at 1.2 GHz |
|---|---:|---:|
| Four-device SGD, busiest slot | 35.75 ms | 23.83 ms |
| GPT-2, four devices | 200.76 ms | 133.84 ms |
| SmolLM, four devices | 219.84 ms | 146.56 ms |

The inference estimates sum the slowest shard at each synchronization point. The aggregate cycles above sum all four devices.

## FPGA evaluation

The [onfpga compiler](tools/fpga-compiler/README.md) synthesizes the serial OpenNPU chip and its RV32 monitor once. A [target profile](examples/fpga/) selects the device database and package pins for placement, routing and native configuration. The experimental Series-7 backend emits a separate raw configuration stream for each device.

```sh
make fpga-synth
make FPGA_PROFILE=examples/fpga/nexys-video/target.mk fpga-native-test
make FPGA_PROFILE=examples/fpga/nexys-a7/target.mk fpga-native-test
```

The first run downloads pinned device data. Reports and netlists go to `outputs/fpga/` and binary images to `build/fpga/`. The tests reconstruct the configured gates and memories from each image and compare the UART and LED outputs to the RTL on every clock. Timing closure and physical programming remain pending. The separate `.onbits` format configures the [OpenNPU fabric](rtl/fpga/fabric/).

[Evaluation targets](tools/fpga-downloader/README.md) include AMD VPK180 for compute and direct links, Altera Agilex 7 M-Series for HBM2e integration, and Synopsys HAPS-200 for multi-FPGA partitioning. `make fpga-rtl` assembles the firmware ROM and packages the SystemVerilog in `outputs/fpga/opennpu.sv`. `make fpga-eval` exercises the portable [AXI master](rtl/fpga/opennpu_axi.sv), synchronous RAMs and serial interface. The [serial board top](rtl/fpga/opennpu_board.sv) loads commands and data, executes the queue and returns results through the UART. Those platforms still require device backends, physical adapters and board measurements.

Run `make fpga-device-suite` to exercise the UART designs and digital scan interfaces, including the [combined device](rtl/opennpu_device.sv). That top connects a relocatable PCIe transaction aperture, the compute engine, a 38-bit AXI4 address path and the peer port. `make fpga-precision-test` routes a complete compute image per packed format. `make fpga-full-test` combines both suites and rechecks every binary from disk. The [Linux path](simulator/src/Scriptable-MacVM/endpoint/README.md) uses Virtio queues in MacVM to drive the compiled [compute RTL](rtl/opennpu.sv). It exercises a different host interface. The [FPGA audit follow-up](docs/audits/fpga-follow-up.md) lists measured results and remaining hardware work.

## Separate tools and CLI

Run `make ui` for all six apps or build just one. Keep the apps in the build directory for project-relative compilation. Each tool has its own entry point. The PyTorch backend is a C++ library.

| Build target | App in build/ | Purpose |
|---|---|---|
| simulator-ui | Open-NPU.app | Live statistics, profiler, chip specifications, open-switch |
| compiler-ui | Compiler.app | Operator compilation, Verilog, firmware ROM and precision builds |
| verification-ui | Verification.app | Core and full verification |
| test-ui | Tests.app | PCI, sockets and numerical tests |
| fpga-ui | FPGA.app | Board self-test and [UART transfers](rtl/fpga/TRANSFER.md) |
| design-ui | Design.app | ASIC budgets and clock scenarios |

```sh
build/oncc -c oncc/examples/projection.on -o build/projection.o
build/npu --help
build/npu verify
build/npu full-test
build/npu compile rtl/compute/mac.sv > build/mac.hpp
build/npu products 1.58
build/npu fpga
```

## Experiments

| Make target | What it checks |
|---|---|
| `firmware` | Assemble the RV32 monitor into the instruction ROM |
| `compile` | [Verilog compiler](verilog/README.md) builds a native chip object and verification headers |
| `cpu`, `tile` | RV32 arithmetic, stalls, traps, 65,536 signed byte products and 64 tile shapes |
| `demo`, `soc` | [Verification reference](tests/verification/reference/cpp/main.cpp) and [clocked emulator](simulator/emulator/README.md) compare output bytes under backpressure |
| `transformer` | Six quantized projections with host attention, residuals and ReLU |
| `products` | [Seven packed DOT variants](tools/products/README.md) and BF16/FP32 conversions |
| `fma-test` | FP16, BF16, TF32, FP32, FP64 and INT64 arithmetic with queue readback |
| `peer-test`, `pcie-test` | Two chips exchanging results through SerDes and the PCIe transaction interface with banked SRAM |
| `burst-test`, `external-dma` | Masked writes, unaligned bursts, backpressure and memory aperture limits |
| `network` | [Switchless open-link](simulator/open-link/README.md) within each 16-NPU node and [open-switch](simulator/open-switch/README.md) between servers in one rack |
| `models` | Reduced ViT and GPT-2 blocks plus the [Miira XS mixer fixture](tests/workloads/miira/README.md) with pinned tokenizer and config, deterministic synthetic weights and a host recurrence |
| `budget`, `study`, `a100`, `h100` | [ASIC bounds](tools/design/README.md) and [scaling assumptions](tools/design/studies/README.md) |
| `fpga-chip-test` | Compare the synthesized serial chip against compiled RTL through GEMM, fault and recovery |
| `fpga-compiler-test` | [FPGA toolchain](tools/fpga-compiler/README.md) from SystemVerilog to configured logic, including RV32, tensor lanes, packed products and RAM |
| `fpga` | [ULX3S RTL](tools/fpga-downloader/README.md) with a known answer, error injection and reset recovery |

## Architecture and provenance

The [architecture](docs/specifications/architecture/README.md) separates the [RISC-V control plane](docs/specifications/cpu-isa/README.md) from the [tensor command ISA](docs/specifications/npu-isa/README.md). The [arithmetic](docs/specifications/arithmetic/README.md) and [memory](docs/specifications/memory-model/README.md) specifications define the reference ABI. The [verification record](tests/verification/README.md) distinguishes emulator evidence from pending hardware milestones.

The [RTL source list](rtl/files.f) orders modules by dependency. [Provenance](rtl/PROVENANCE.md) records their origins and verification scope. See [contribution rules](CONTRIBUTING.md) and the [brand assets](docs/brand/OpenNPU.svg).
