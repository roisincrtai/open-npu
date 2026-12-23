# Open-NPU

We launched this project to challenge the rise of an **AI oligarchy** dominated by NVIDIA and Anthropic. Our mission is to democratize AI computing by developing an open-source NPU/GPU, with the initial goal of matching the performance of NVIDIA’s A100 and H100 GPUs.

## Get the source

```sh
git clone --recurse-submodules git@github.com:roisincrtai/open-npu.git
cd open-npu
git -C miira-llm remote set-url --push origin disabled://read-only
```

For an existing checkout run `git submodule update --init --recursive`. Miira is a pinned, read-only workload dependency. Never edit or push it from Open-NPU. Git stores the pinned revision and fetch URL. The push guard is local to each clone.

**v0.1 runs on a workstation.** It specifies a RISC-V control plane and an independent tensor command set. A Python mathematical model and a C++ functional simulator execute the same quantized linear layer. The example uses synthetic data. Miira LLM is the intended first model integration.

## Run the experiment

From the repository root, use Make, Python 3.10+ and a C++17 compiler. No external Python packages, model weights or FPGA tools are needed.

```sh
make test
make demo
make study
```

The [demo](benchmarks/projection.py) projects two four-element token vectors into three channels. The [encoder](compiler/commands.py) allocates scratchpad space, packs the weights and emits five commands. The [runtime](runtime/functional.py) runs the [simulator](simulator/main.cpp) and the demo checks each output against the [reference](verification/reference/integer.py).

```text
5 commands, 32 host bytes
token 0 -> [-5, -1, 12]
token 1 -> [18, -3, -8]
```

The [tests](verification/functional/) cover the binary format, every signed INT8 product, all 32 shift amounts, saturating conversion, wraparound, data movement and fault handling. The [scaling study](research/scaling.py) computes theoretical ceilings. Hardware throughput, power and timing remain unmeasured.

## Design documents

- [Architecture and roadmap](specifications/architecture/README.md) describes the processor, implementation boundaries and verification milestones.
- [Control plane](specifications/cpu-isa/README.md) defines the role of RISC-V.
- [Command ISA](specifications/npu-isa/README.md), [arithmetic](specifications/arithmetic/README.md) and [memory model](specifications/memory-model/README.md) define the executable v0.1 profile.
- [Feasibility study](research/README.md) separates the first FPGA experiment from the long-term ASIC goals.
- [Contribution and provenance rules](CONTRIBUTING.md) cover independent implementation and evidence for hardware packages.

The current release is [source-available for non-commercial use](LICENSE.md). The mission describes our ambition. Commercial use restrictions fall outside the [Open Source Definition](https://opensource.org/osd).
