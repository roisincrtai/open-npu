# Programmable logic fabric

OpenNPU contributors, ONFAB1 revision 1. The [cell](cell.sv), [row](row.sv) and [fabric](fabric.sv) implement a project-designed serial scan chain, per-input routing multiplexers, LUT6 tables and clocked feedback. The eight-row implementation is handwritten. It uses ordinary SystemVerilog wires and registers. No third-party RTL, primitive libraries, device databases or vendor-generated logic were used.

The [format specification](../../../tools/fpga-compiler/README.md#fabric-and-image-format) defines the scan order and geometry. The standalone [fabric generator](../../../tools/fpga-compiler/src/core/fabric.cpp) emits a separate flattened implementation and supports the ONFAB2 synchronous RAM extension. Reproduce the alternate target with `build/onfpga fabric --name compact --fabric tools/fpga-compiler/fabrics/compact.fabric` after `make fpga-compiler`.

Run `make fpga-compiler-test` with C++17 and the project Verilog compiler. The [scan tests](../../../tests/fpga/check.cpp) check exact frame length, pause and recovery, output gating and functional edges. The [RAM tests](../../../tests/fpga/memory.cpp) exercise all staging addresses. The initial verification used GCC 16.2.0. Review evidence is the executable regression suite. Independent formal verification, physical timing and board validation remain open.
