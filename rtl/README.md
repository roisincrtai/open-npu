# OpenNPU hardware

The [v3.0 compute top](v3.0/chip.sv) accepts one eight-word descriptor per valid/ready handshake. A last beat seals the store and releases the [SoC](v1.0/npu_soc.sv) from reset. The host checks complete memory spans before submission. The hardware rejects invalid opcodes, zero lengths, invalid shift widths and overflow of the 256-entry store. Reset starts the next submission. Counters track execution cycles, DMA bytes, MAC steps and stalls after command loading.

| Function | SystemVerilog |
|---|---|
| Control | [RV32](v0.2/rv32.sv), [doorbell and queue](v0.4/queue_control.sv), [sequencer](v0.4/sequencer.sv) |
| Compute | [Array row](v1.0/array_row.sv), [tensor MAC](v0.3/tensor_lane.sv), [vector add](v0.3/vector_lane.sv), [requantization](v0.2/requant.sv) |
| Local memory | [128 KiB scratchpad](v0.4/scratch.sv) |
| Precision blocks | [Packed lanes](v0.6/packed/), [floating-point conversions](v0.6/float_cast.sv) |
| Fabric | [open-link](v0.7/open_link.sv), [ingress priority](v0.7/open_switch.sv), [PCIe windows](v3.0/pcie_ntb.sv), [rack switch arbiter](v3.0/rack_arbiter.sv) |
| Board tests | [ULX3S](v1.0/ulx3s.sv), [serial transfer](v3.0/fpga_uart.sv) |

Run `make firmware compile` to assemble [monitor.S](../firmware/src/core/monitor.S) into the RV32 instruction ROM and compile the design. Run `make soc mutation products network` to verify it. Packed precision variants, the network, board harness and scaling studies have separate tops. The live queue implements INT8 GEMM with INT32 accumulation. The external memory and host interface are transaction ports. A physical PCIe endpoint and HBM PHY are outside this top.
