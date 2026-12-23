# oncc

The OpenNPU operator compiler accepts a single kernel per source file. The C++ front end checks shapes and assigns scratchpad addresses. The [lowering pass](src/core/lowering.hpp) is shared with the PyTorch runtime. The compiler emits an OpenNPU queue for the device and [LLVM IR](https://llvm.org/docs/LangRef.html) for the host launch function. Clang invokes LLVM to generate an object or assembly for the host. The separation of host and device outputs follows the [nvcc driver model](https://docs.nvidia.com/cuda/cuda-compiler-driver-nvcc/index.html). The source language is specific to OpenNPU.

```sh
make oncc-test
build/oncc -c oncc/examples/projection.on -o build/projection.o
build/oncc -S oncc/examples/projection.on -o build/projection.s
build/oncc --emit-llvm oncc/examples/projection.on -o build/projection.ll
build/oncc --device-only oncc/examples/projection.on -o build/projection.queue
```

| Syntax | Result |
|---|---|
| `gemm i8 M K N` | Signed INT8 matrices M × K and K × N produce M × N INT32 words |
| `linear i8 M K N SHIFT` | Add N bias words, shift by 0–31 with ties to even and clamp to signed bytes |

Pack the two row-major inputs consecutively and align bias words to four bytes. Allocate at least the printed image size. Output starts at offset zero. Each input must fit in one 128 KiB kernel including outputs and intermediates. LibTorch partitions larger matrices before calling the same lowering pass.

The exported function `oncc_launch(image, length, submit)` checks the image pointer, capacity and callback, then calls the transport with the descriptors, descriptor count, image pointer and required size. See [the executable ABI test](../tests/oncc/launch.cpp). The device-only output is the raw little-endian [command stream](../specifications/npu-isa/README.md). The firmware and Verilog builds are independent of operator compilation.
