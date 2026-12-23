# Native PyTorch inference

Use LibTorch 2.9.1 on a little-endian host. On Apple silicon run `make torch-env`. Otherwise supply `LIBTORCH=/absolute/path/to/libtorch` with include and lib directories. Run `make torch-test`. The plugin uses the C++ dispatcher and the TorchScript graph API. There is no separate runtime language or device registration step.

```cpp
#include "backend.hpp"
auto compiled = opennpu::compile(model, opennpu::target("opennpu-sim"));
auto result = compiled.forward(inputs);
```

[opennpu-sim](opennpu-sim/src/core/backend.cpp) clocks the same libopennpu-rtl library as the emulator. [opennpu](opennpu/src/core/run.cpp) selects the [device transport](../../driver/linux/src/core/submit.hpp). Select a Linux device with `OPENNPU_DEVICE=3`. An inaccessible chip reports an error. No automatic simulator fallback occurs.

The compiler clones the module and replaces matching linear, matmul, mm, bmm, addmm and conv2d nodes. Inputs are finite dense CPU FP32, FP16 or BF16 matrices. The C++ backend dynamically quantizes left rows and right columns to signed INT8. Each command submission contains LOAD, GEMM and STORE. It splits M, N and K at 64, 128 and 480, adds partial results modulo 2³² and rescales on the CPU. Bias, unsupported nodes, softmax, normalization, patch extraction and sampling stay in LibTorch. The custom autograd rule submits matrix gradients to the selected backend using a straight-through estimate. Graphs with no matching operations cannot pass the inference runner. Arbitrary checkpoints, custom tokenizers and model-specific signatures require adapters.

## Run a trusted model

```sh
make torch-test
build/npu-model build/causal.pt opennpu-sim 2 '1 2 3'
OPENNPU_DEVICE=0 build/npu-model model.pt opennpu 3 '7454 2402 257 640'
```

The runner accepts one INT64 [1,time] token input and floating logits [1,time,vocabulary], directly or first in a tuple. Each step reports the next token ID, cycles, products and submissions. The backend is a library with standalone CLI clients. Only load trusted archives.

For a driver-only Linux build, use `make -f driver/linux/guest.mk build/npu-model-chip build/chip-llm`. The client links libopennpu-chip.so. A simulator request to that library fails. The C++ API `opennpu_select_device(index)` selects a PCI slot on the calling thread, and −1 restores environment selection. See [training and inference](../../tests/pytorch/README.md) for synchronous multi-device SGD and two complete pretrained decoders.

## Trained regression

`make llm-data` verifies the [TinyStories-1M weights](https://huggingface.co/roneneldan/TinyStories-1M/tree/77f1b168e219585646439073245fe87e56b3023e) before execution. The C++ GPT-Neo adapter reads tensor records by index for this exact revision, performs eight layers with global and local causal attention, and projects onto the tied 50,257-token vocabulary. No checkpoint is committed. Use `make llm` for direct simulation and `make chip-llm` on Linux. For other input tokens use `build/generate-llm build/models-data/tinystories/pytorch_model.bin opennpu-sim 3 7454 2402 257 640`.

For “Once upon a time” the expected continuation is “, there was”. Both transports produced token IDs 11, 612 and 373. Each step used 305 matrix products and 705 submissions. The minimum cosine similarity to the respective host FP32 baseline exceeded 0.999. The 39,158,459 cycles would take 391.585 ms at an assumed 100 MHz. This excludes CPU operations, host transfers between processes, VM scheduling and compilation. It is not a measured token rate.
