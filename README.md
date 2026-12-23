<picture>
  <source media="(prefers-color-scheme: dark)" srcset="brand/OpenNPU-dark.svg">
  <img src="brand/OpenNPU.svg" alt="OpenNPU" width="410">
</picture>

We launched this project to challenge the rise of an **AI oligarchy** dominated by NVIDIA and Anthropic. Our mission is to democratize AI computing by developing an open-source NPU/GPU, with the initial goal of matching the performance of NVIDIA’s A100 and H100 GPUs.

**v3.0 adds 64- and 208-cluster scaling studies and PyTorch inference to the emulator-verified v1.0 reference.** Open-NPU combines an independently implemented RISC-V controller, a queue-driven 8 × 8 INT8 tile and a 128 KiB scratchpad. The ULX3S self-test runs as RTL in our own compiler and emulator. FPGA mapping and board verification, ASIC physical design and measured GPU comparisons remain pending.

The [non-commercial licenses](LICENSE.md) currently make this a source-available project. The mission describes our ambition. The commercial-use restriction falls outside the [Open Source Definition](https://opensource.org/osd).

## Build and verify

Use Make, C++17, Git and Python 3.10+ with its standard library. GitHub SSH access to the pinned Miira repository is needed for full verification. The build uses no third-party EDA tools or IP cores.

```sh
git clone git@github.com:roisincrtai/open-npu.git
cd open-npu
make submodules
make -j4 test
```

All dependencies live under `submodules/`. The setup command checks out the pinned Miira revision and the preprint template, then disables pushes to both local origins. Run it in every clone. Only fetch from upstream. This local guard cannot change GitHub account permissions. The build reads fixture data without modifying the dependency.

## Run a trained language model

The [PyTorch integration](pytorch/backend/README.md) registers `opennpu` for functional execution and `opennpu-sim` for clocked RTL. Both use dynamic INT8 matrix multiplication and keep unsupported operations on the CPU. The model stays in PyTorch. Import `opennpu_sim` and use `torch.compile(model, backend="opennpu-sim")` under inference mode.

```sh
make torch-env
make llm-data
make -j4 full-test
```

These additional targets use uv, Python 3.13 and a digest-checked TinyStories-1M checkpoint stored in the ignored build directory. The full suite includes the core tests, PyTorch integration and trained generation. The three-token example used 39,158,459 emulated device cycles. Both OpenNPU backends agreed on all output logits. The top token matched eager PyTorch at each step.

## Workbench and CLI

On macOS with Xcode, run `make ui` and open `build/Open-NPU.app`. Keep the app in the build directory beside its tools. Select an experiment in the sidebar and click **Run** or press Command-Return. The Swift app and CLI share commands and exit codes. Each tool keeps its C++ engine in `src/core/` and Swift controls in `src/ui/`. Python handles independent references and test orchestration.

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
| `compile` | [Verilog compiler](verilog/README.md) translates the supported RTL subset into C++ |
| `cpu`, `tile` | RV32 arithmetic, stalls, traps, 65,536 signed byte products and 64 tile shapes |
| `demo`, `soc` | [Functional model](simulator/src/core/main.cpp) and [clocked emulator](emulator/README.md) compare output bytes under backpressure |
| `transformer` | Six quantized projections with host attention, residuals and ReLU |
| `products` | [Six compile-time arithmetic variants](products/README.md) and BF16/FP32 conversions, separate from the INT8 command ABI |
| `network` | [Switchless open-link](open-link/README.md) within each 16-NPU node and [open-switch](open-switch/README.md) between nodes |
| `models` | Reduced ViT and GPT-2 blocks plus the [Miira XS mixer fixture](miira/README.md) with pinned tokenizer and config, deterministic synthetic weights and a host recurrence |
| `budget`, `study`, `a100`, `h100` | [ASIC bounds](asic/README.md) and [scaling assumptions](research/README.md) |
| `fpga` | [ULX3S RTL](fpga/README.md) with a known answer, error injection and reset recovery |

## Architecture and provenance

The [architecture](specifications/architecture/README.md) separates the [RISC-V control plane](specifications/cpu-isa/README.md) from the [tensor command ISA](specifications/npu-isa/README.md). The [arithmetic](specifications/arithmetic/README.md) and [memory](specifications/memory-model/README.md) specifications define the reference ABI. The [verification record](verification/README.md) distinguishes emulator evidence from pending hardware milestones.

RTL lives under the version that introduced it. Later designs reuse prior units. Each package includes a provenance record. See [contribution rules](CONTRIBUTING.md) and the [brand assets](brand/OpenNPU.svg).
