# Open-NPU

I started Open-NPU to challenge the growing dominance of NVIDIA and Anthropic in AI, with the initial goal of building an open-source processor that rivals NVIDIA’s A100 and H100 GPUs in inference performance.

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

The project intends to publish hardware, software and documentation under open licenses. License selection is pending. This snapshot makes no license grant.
