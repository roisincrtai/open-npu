<picture>
  <source media="(prefers-color-scheme: dark)" srcset="brand/OpenNPU-dark.svg">
  <img src="brand/OpenNPU.svg" alt="OpenNPU" width="410">
</picture>

We launched this project to challenge the rise of an **AI oligarchy** dominated by NVIDIA and Anthropic. Our mission is to democratize AI computing by developing an open-source NPU/GPU, with the initial goal of rivaling NVIDIA’s H200 GPU, Huawei’s Ascend NPUs, and Google’s TPUs.

**v3.0 adds 64- and 208-cluster scaling studies and PyTorch inference to the emulator-verified v1.0 reference.** Open-NPU combines an independently implemented RISC-V controller, a queue-driven 8 × 8 INT8 tile and a 128 KiB scratchpad. The ULX3S self-test runs as RTL in our own compiler and emulator. FPGA mapping and board verification, ASIC physical design and measured GPU comparisons remain pending.

The [non-commercial licenses](LICENSE.md) currently make this a source-available project. The mission describes our ambition. The commercial-use restriction falls outside the [Open Source Definition](https://opensource.org/osd).

## Build and verify

Use Make, C++17, Git and POSIX shell utilities. GitHub SSH access to the pinned Miira repository is needed for full verification. The build uses no third-party EDA tools or IP cores.

```sh
git clone git@github.com:roisincrtai/open-npu.git
cd open-npu
make submodules
make -j4 test
```

All Git dependencies live under `submodules/`. Setup checks out the pinned Miira, Scriptable-MacVM, tiny-lua and preprint template revisions and disables pushes to each local origin. Run it in every clone. Only fetch from upstream. This local guard cannot change GitHub account permissions. Lua is optional and unused by the simulation.

## Run a trained language model

The [C++ PyTorch integration](pytorch/backend/README.md) lowers supported LibTorch graph operations to INT8. `opennpu-sim` clocks the compiled SystemVerilog with assembled RV32 firmware. `opennpu` submits the same commands to the [Linux PCI driver](driver/linux/README.md). Other operations stay on the host. The chip path requires a compatible device.

```sh
make torch-env
make llm-data
make -j4 full-test
```

The setup target downloads standalone LibTorch for Apple silicon. On Linux set `LIBTORCH` to a native installation. The checkpoint target verifies the pinned TinyStories-1M weights. Both the local and guest runs generated the same three tokens as greedy CPU inference, in 39,158,459 device cycles each. This measures the accelerated operations only.

## Configure and inspect a chip

Open **Chip simulator** in the workbench, or use the [simulator options](simulator/README.md). The same C++ tools drive both interfaces.

```sh
NPU_SERVERS=8 NPU_CHIPS=16 NPU_CORES=2 NPU_THREADS=2 NPU_MW=250 make cluster
make cycles MHz=100
make mutation socket-test uart-test
```

[Linux guest setup](simulator/src/Scriptable-MacVM/endpoint/README.md) explains how to reproduce PCI enumeration, test all 16 devices and run the chip backend. FPGA transfers use the [standalone UART RTL](rtl/v3.0/TRANSFER.md). FPGA programming, synthesis and placement remain open.

## Workbench and CLI

On macOS with Xcode, run `make ui` and open `build/Open-NPU.app`. Keep the app in the build directory beside its tools. Select an experiment in the sidebar and click **Run** or press Command-Return. The Swift app and CLI share commands and exit codes. Each tool keeps its C++ engine in `src/core/` and Swift controls in `src/ui/`. C++ implements the independent numerical checks. The kernel driver and guest host bridge use Linux C interfaces.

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
| `compile` | [Verilog compiler](verilog/README.md) translates the supported RTL subset into C++ |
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
