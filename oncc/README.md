# oncc

The OpenNPU operator compiler accepts a single kernel per source file. The C++ front end checks shapes and assigns scratchpad addresses. The [lowering pass](src/core/lowering.hpp) is shared with the PyTorch runtime. The compiler generates machine code, assembly, device queues and FPGA job images in C++17. It runs without a system assembler, compiler subprocess or LLVM library.

## Standalone device compilation

```sh
make oncc-device
build/oncc --device-only oncc/examples/projection.on -o build/projection.queue
make oncc-device-test
```

A C++17 compiler builds `build/oncc`. Once built, the executable needs only the system runtime to translate a kernel to a queue. The device test hides external tools from the compiler, checks the queue byte for byte and executes both supported operators against the compiled RTL.

## Host launcher

The [AArch64](src/core/arm64.cpp) and [x86-64](src/core/x86_64.cpp) encoders emit position-independent instructions. The launch function checks the buffer and callback, computes a PC-relative pointer to the embedded queue and tail-calls the transport. The queue stays in the same section, so the object needs no relocations. The [Mach-O](src/core/macho.cpp) and [ELF64](src/core/elf.cpp) writers serialize the headers, section tables and exported symbol directly.

Without `-o`, assembly listings go to `outputs/oncc/` and binary artifacts go to `build/operators/`. The default mode and `-c` produce a relocatable host object. Use `-S` for assembly. The default target follows the host. Cross targets are `arm64-macos`, `x86_64-macos`, `aarch64-linux` and `x86_64-linux`. Link the resulting object into a host application with its usual linker. The previous LLVM IR output option has been removed.

```sh
make oncc-test
build/oncc -c oncc/examples/projection.on -o build/projection.o
build/oncc -S oncc/examples/projection.on -o outputs/oncc/projection.s
build/oncc --target aarch64-linux -c oncc/examples/projection.on -o build/linux.o
```

## FPGA image

```sh
make oncc-fpga-test
build/oncc --fpga-image build/standalone.in oncc/examples/projection.on -o build/projection.bin
```

The [serial board](../rtl/fpga/TRANSFER.md) takes a job image with descriptors at byte 0, count minus one at 8192 and the input buffer at 8193. Supply the exact image size reported by `--device-only`, including space for output. The 57,343-byte limit belongs to the staging RAM. This file is loaded after FPGA configuration.

## Operator language

| Syntax | Result |
|---|---|
| `gemm i8 M K N` | Signed INT8 matrices M × K and K × N produce M × N INT32 words |
| `linear i8 M K N SHIFT` | Add N bias words, shift by 0–31 with ties to even and clamp to signed bytes |

Pack the two row-major inputs consecutively and align bias words to four bytes. Allocate at least the printed image size. Output starts at offset zero. Each input must fit in one 128 KiB kernel including outputs and intermediates. LibTorch partitions larger matrices before calling the same lowering pass.

The exported function `oncc_launch(image, length, submit)` checks the image pointer, capacity and callback, then calls the transport with the descriptors, descriptor count, image pointer and required size. See [the executable ABI test](../tests/oncc/launch.cpp). The device-only output is the raw little-endian [command stream](../docs/specifications/npu-isa/README.md). The firmware and Verilog builds are independent of operator compilation.
