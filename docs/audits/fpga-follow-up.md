# FPGA implementation follow-up

This review revisits the [audit of 2c9a256](fpga-2c9a256.md). The four original probes now pass. The evidence covers synthesized digital logic and experimental configuration images on two Series-7 parts. Board startup, electrical operation and timing closure remain open.

## Synthesis and integration

| Top | LUT6 | Flip-flops | Logical memories |
|---|---:|---:|---:|
| opennpu | 54,663 | 5,500 | 12 |
| opennpu_axi | 55,535 | 5,890 | 12 |
| opennpu_pcie | 55,834 | 5,998 | 28 |
| opennpu_device | 56,212 | 6,324 | 12 |
| rack_switch | 3,877 | 24 | 0 |
| opennpu_board | 54,790 | 5,859 | 13 |
| opennpu_board, 2 cores × 2 contexts | 109,394 | 11,645 | 28 |
| opennpu_board, 4 cores × 8 contexts | 218,801 | 23,217 | 80 |

Counts precede the optional scan adapter, hard memory splitting and placement. All use packed INT8. The [audit](../../tests/fpga/audit.sh) checks four independent compute hierarchies and 32 staging banks on the large profile. It exceeds the available logic on the two example parts. Only the single and dual serial variants reached native images.

* The [compute top](../../rtl/opennpu.sv) always uses registered scratch memory. The [exchange SRAM](../../rtl/memory/sram_bank.sv) reads each byte lane into a dedicated register. Both paths now infer synchronous memories.
* The serial board instantiates one independent command processor and datapath per core. Each context selects private staging storage. Multiple contexts on a core share execution resources. The reported chip count, target clock and nominal memory capacity do not instantiate extra physical devices or clock generators.
* The [device top](../../rtl/opennpu_device.sv) joins the PCIe transaction interface, AXI master, peer link and compute engine. The configured capacity bounds DMA in decimal GB. The device test covers the final aligned beat, the first invalid address, relocated BAR access, interrupt, completion stalls, error handling and restart.
* Synthesis invalidates the previous netlist before lowering a design. The physical tool rejects an incomplete synthesis. An old binary may remain in the build directory after a failure. Check both exit status and the current stage records.

## Configuration images

From the repository root, `make fpga-full-test` runs the [two target profiles](../../examples/fpga/README.md), audit probes, timing scenarios, scan tests, dual-core comparison, packed configurations and a final decode of all 15 run outputs. During development the stages were run separately, including retries of individual designs. The default compute image and the INT8 precision run exercise the same design.

The [reader](../../tools/fpga-compiler/src/targets/series7/extract.cpp) starts from a device database, pin assignments and the raw binary. It reconstructs LUT inputs, register feedback, clock trees and memory connections without synthesis, placement or route reports. It resolves unselected IMUX defaults from the pinned device database. The writer and reader share the database, packet parsing, CRC and ECC implementations. Agreement cannot rule out a shared specification error.

* The UART comparisons cover 1,260,778 clocks on each single-core configuration and 2,497,678 on the dual configuration. Tests reject a changed WBSTAR sequence, swapped clock and reset pins, corrupted frames, damaged CRC, truncation and the wrong part.
* The [scan tests](../../tests/fpga/scan.cpp) drive wide interfaces through four pins. Compute tests check signed GEMM, bias, requantization, the selected DOT variant and six WDOT modes. The combined device test compares all 333 output bits with compiled RTL on each functional edge. It also connects two instances, transfers a computed result over a stalled four-lane peer path and checks the receiving AXI write.
* The delay regression assigns unit costs to switches and LUTs on the A7 example. The longest path under those assumptions crosses 333 LUTs and 1,823 switches. The analysis reports 9,790 timing endpoints and detects intentionally impossible setup and hold requirements. These synthetic values provide no speed-grade or board frequency guarantee.

## Runtime evidence

The [simulator](../../simulator/src/core/rtl.cpp) drives the compiled compute top. A multiply-accumulate mutation changes the signed result from 6 to −6, and a firmware instruction changes 117 clocks to 118. The host command was

```sh
make -j4 full-test torch-coverage guest-kit build/libopennpu.so fpga-rtl fpga-eval \
    -o build/torch-test -o build/operator-test -o build/generate-llm -o build/npu-model
```

GCC 16.2 compiled the hardware tools and simulator core. Four existing Apple LibTorch clients were reused for C++ ABI compatibility. The six existing signed window test apps and the artifact check ran separately. The macOS apps were not rebuilt. No external EDA executable or LLVM backend was used to generate FPGA images.

In a visible, logged-in Ubuntu ARM64 guest, the rebuilt driver passed recovery and arithmetic on four tiny-2G PCI functions. The existing Linux LibTorch clients ran 17 operator tests per slot and the [training and inference workloads](../../README.md#linux-end-to-end-results). SmolLM exceeded the logit similarity threshold but disagreed with the FP32 next token. Unsupported operations execute on the host. The coverage inventory still reports partial name overlap with 9 of 613 ATen header families.

## Open hardware work

MacVM uses a Virtio queue connected to the compiled compute top. Its driver tests do not establish compatibility with the FPGA transaction registers. The scan adapters exercise digital transactions. Physical PCIe link training, configuration space, an interrupt delivery bridge, HBM PHY and controller, a 15-port peer implementation, multiple guest roots, full device design-rule checks and calibrated timing remain outstanding. Native backends for Versal, Agilex, HAPS and ECP5 are absent. No FPGA or ASIC was programmed or measured.
