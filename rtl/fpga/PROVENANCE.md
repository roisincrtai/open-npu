# FPGA hardware implementation

OpenNPU contributors, post-v3.0. The portable FPGA modules use project-authored SystemVerilog. The build selects no vendor IP or device-specific RAM primitive. The register transfers expose a single synchronous clock. [Board examples](../../examples/fpga/) supply pin assignments and mapping profiles. Timing, power and physical measurements remain open.

| Circuit | Implementation and checks |
|---|---|
| [Scratchpad](scratch_bram.sv) | Four arrays of 32,768 bytes each. A request registers a full word and a byte selector. Valid stays high until acceptance. [Tests](../../tests/rtl/bram.cpp) cover lane masks, read stalls, reset preservation and high addresses. |
| [Staging memory](staging_ram.sv) | One synchronous 65,536-byte store per [context](context_bank.sv.in) in each [core](serial_core.sv). [UART](serial_bus.sv) and [loader](command_loader.sv) take turns owning the port. [Board integration](opennpu_board.sv) holds LOAD until the registered byte arrives. The [serial test](../../tools/fpga-downloader/src/core/transfer.cpp) drives RX and samples TX. |
| [AXI4 master](axi_master.sv) | Single-beat INCR accesses with 38 address bits, 64 data bits, eight write strobes and one transaction in flight. Separate flags retire AW and W. The [top](opennpu_axi.sv) connects to [window DMA](evaluation.sv). The [bus test](../../tests/rtl/axi.cpp) delays responses, changes write acceptance order and injects response errors. |
| [ULX3S](../../examples/fpga/ulx3s/ulx3s.sv) | A known-answer ROM and six-byte comparator drive eight status LEDs. The [test](../../tools/fpga-downloader/src/core/selftest.cpp) changes a stored byte between computation and readback. |

Use `make fpga-rtl fpga-eval fpga` from the repository root. The [source order](../files.f) follows child dependencies. The [hardware compiler](../../verilog/README.md) provides the clocked verification models. The [repository provenance record](../PROVENANCE.md) covers the compute hardware and arithmetic. The tests exercise selected protocol behavior and do not establish AXI compliance or RAM inference on a particular device.
