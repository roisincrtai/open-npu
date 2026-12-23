# FPGA implementation audit at 2c9a256

**Result — incomplete.** The milestone demonstrated the single-chip UART fixture through a software flow for two related FPGA parts. The evidence supports a narrower claim than full-chip implementation or hardware verification. The physical toolchain, product configuration and test coverage have the gaps below.

## Reproduction

The audit reused the existing native compiler binaries, firmware, device caches and two images. It repeated synthesis, ran the mapped logical test, and exercised the physical mapper on a separate small test case. It did not repeat the full host suite or program a board. To regenerate the prerequisites from the repository root with GNU C++ and C compilers, run

```sh
make fpga-retarget-test
sh tests/fpga/audit.sh
```

The [diagnostic](../../tests/fpga/audit.sh) returned 1 with four findings on the audited revision. Its generated inputs and reports use `outputs/fpga/audit*`. Test images stay in `build/fpga/`. The diagnostic checks the two existing images separately from the fresh synthesis probes.

## Four reproduced gaps

| Probe | Observed outcome | Cause and consequence |
|---|---|---|
| Synthesize [opennpu](../../rtl/opennpu.sv) | Rejected `compute.soc.local_ram.word_out[0]` | With the memory selector exposed, the asynchronous scratchpad remains reachable. [Synthesis](../../tools/fpga-compiler/src/core/synthesis.cpp) rejects that read pattern. The serial wrapper ties the selector high to use synchronous RAM. |
| Synthesize [opennpu_pcie](../../rtl/pcie/endpoint.sv) | Rejected `exchange.bank0.lane0` | [Masked SRAM](../../rtl/memory/sram_bank.sv) merges four lane reads in one expression. The inference pass requires a dedicated whole-register read per array. The PCIe top cannot currently reach placement. |
| Change the product profile | Byte-identical serial netlists | The second generated profile specifies four cores, eight contexts, four chips, 160 GB, 250 MHz and PCI ID 10f1. [chip.sv](../../rtl/core/chip.sv) uses the profile's issue gate. The other fields do not instantiate replicas, a memory controller, a clock generator or a PCI interface. Both runs left the issue gate fully open. |
| Reuse one run name after synthesis fails | An old register design produced a new image and `verified` status | [Synthesis](../../tools/fpga-compiler/src/core/main.cpp) marked the run incomplete and retained the previous netlist. The [device CLI](../../tools/fpga-compiler/src/physical/main.cpp) read that file without checking the stage status. This reproduces a risk of stale builds. The earlier serial netlist did match a fresh synthesis byte for byte. |

The serial baseline and changed profile both yielded ONNET SHA-256 `a44868702bde812749ea61b788d76358e5912ce0882c902de2edaddecc5f7db3`. Changing the packed arithmetic source separately did affect the logical design. The serial top synthesized with all seven packed variants, including ternary. Only the default INT8 build had two device runs in the milestone. The [packed unit and floating-point reduction lane](../../rtl/core/npu_soc.sv) coexist with the INT8 tensor array. Synthesizing the variants does not establish equivalent tensor throughput across formats.

## What the two FPGA runs measured

* [opennpu_board](../../rtl/fpga/opennpu_board.sv) contains the monitor, RV32 controller, queue, compute logic, DMA and on-chip staging and scratch memories. Peer traffic is disabled at the pins. The default logical netlist had 54,716 LUTs, 5,850 registers and 13 memories. Separate synthesis probes succeeded for `opennpu_axi` and `rack_switch`. Neither had a physical implementation in these images.
* Both profiles use the same [Series-7 backend](../../tools/fpga-compiler/src/targets/series7/) and [pinned public device data](../../examples/fpga/series7/PROVENANCE.md). The image files differ. The placer and router use a subset of resources, one global clock, LUT arithmetic and RAMB18 mapping. Zero contested tracks applies to the constructed graph. The flow has no delay-based timing closure, full device design-rule validation, or board readback. The [other board targets](../../examples/fpga/Makefile.inc) run portable tests. VPK180, Agilex 7, HAPS-200 and ULX3S lack native backends here.
* The [image reader](../../tools/fpga-compiler/src/targets/series7/image.cpp) checks packet fields, frame padding, ECC and CRC using the writer's algorithms. The build compares frame data with its own in-memory map. In a separate probe, replacing the initial WBSTAR write with two idle words before the CRC reset still passed standalone verification. The standalone check does not enforce the writer's exact initialization sequence. Whether the modified stream would boot is unknown.
* The [mapper](../../tools/fpga-compiler/src/targets/series7/map.cpp) checks used routing selections and reads back LUT truth tables. Its recovery step retains logical connectivity, flip-flop relationships and mapper-supplied RAM ports. The [UART test](../../tests/fpga/native.cpp) reads this logical graph. Both `configured.net` inputs had SHA-256 `89e8083e9b607468b16e46015650fc1790912869aeb6b563d96b2b2284b7c079`. Identical logic is expected after retargeting. The test cannot independently detect a bad physical pin binding, clock tree or RAM configuration.
* The 1,213,038 cycles cover serial transfers, two 1×1 products (−2 × 3 and 7 × 6), a rejected opcode and recovery. The test compares TX and eight status bits each cycle. This leaves larger matrix operations, other operator paths, physical timing, electrical behavior and startup unverified on these targets.

## Wider project coverage

The archived host log contains 91 lines starting with PASS, including repeated parameterized cases. The previous run used `make full-test torch-coverage guest-kit build/libopennpu.so` with four existing LibTorch clients marked old via Make's `-o` option. The separate retargeting run covered the two example devices. The [release target](../../Makefile) additionally calls UI and guest tests. The [guest kit](../../simulator/Makefile.inc) packages files. That run did not execute the [Linux workloads](../../tests/pytorch/README.md) or establish new CIFAR-10, GPT-2 or SmolLM results.

The [Linux driver](../../driver/linux/README.md) and [MacVM provider](../../simulator/src/Scriptable-MacVM/endpoint/README.md) use a Virtio queue. The [host simulation](../../simulator/src/core/rtl.cpp) drives the compiled compute top. The separate PCIe RTL expects decoded transactions for a fixed BAR and depends on external configuration and link layers. A VM workload therefore cannot prove that the RTL endpoint implements the driver's queue contract. Multiple simulated servers also share a guest in [PCI mode](../../simulator/README.md).

[oncc](../../oncc/README.md) lowers two operator forms, INT8 GEMM and linear. The [LibTorch backend](../../pytorch/backend/README.md) rewrites 17 graph patterns and leaves other work on the host. The local coverage inventory marked 9 of 613 generated ATen header families partial and 604 unimplemented. The inventory measures name overlap. Dispatch overloads and kernel equivalence require separate checks. There is no evidence of operator parity or measured ASIC performance in the FPGA results.
