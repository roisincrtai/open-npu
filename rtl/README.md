# OpenNPU RTL

Start at [opennpu.sv](opennpu.sv). The chip accepts a complete descriptor on each valid/ready handshake. The first accepted descriptor loads the issue registers directly. The final beat seals the store and releases the compute core. Each retirement reads the next row into those registers on the rising edge. The RV32 CPU controls issue and reads completion status. The independent tensor and vector datapaths operate on scratchpad data. All chip modules use a synchronous clock.

| Hardware | Source |
|---|---|
| Command store and counters | [Chip](core/chip.sv), [clocked descriptor banks](control/command_bank.sv), [bounds and overlap checks](control/descriptor_guard.sv), [queue](control/queue_control.sv) |
| Control | [RV32 CPU](control/rv32.sv), [sequencer](control/sequencer.sv) |
| Tensor datapath | [Integration](core/npu_soc.sv), [array row](compute/array_row.sv), [MAC](compute/tensor_lane.sv), [add](compute/vector_lane.sv), [requantization](compute/requant.sv) |
| Packed integer | [DOT engine](compute/packed_dot.sv), [seven build choices](compute/packed/) |
| Wide arithmetic | [WDOT engine](compute/fp/wide_dot.sv), [fused multiply-add](compute/fp/fma.sv), [rounding](compute/fp/round.sv) |
| Local memory | [128 KiB scratchpad](fpga/scratch_bram.sv), [synchronous SRAM banks](memory/sram_bank.sv), [burst channel](memory/burst_channel.sv) |
| Direct peers | [Sender](link/peer_tx.sv), [serializer](link/link_tx.sv), [receiver](link/peer_rx.sv), [deserializer](link/link_rx.sv) |
| Rack | [Source arbitration](switch/open_switch.sv), [PCIe windows](switch/pcie_ntb.sv), [rack crossbar](switch/rack_switch.sv), [egress](switch/rack_arbiter.sv) |
| FPGA | [External memory](fpga/evaluation.sv), [serial board](fpga/opennpu_board.sv), [ULX3S fixed test](../examples/fpga/ulx3s/ulx3s.sv) |

## FPGA implementation

[Synthesis](../tools/fpga-compiler/README.md) uses portable RTL. Select a [device profile](../examples/fpga/) after synthesis to map the serial top. The [programmable logic fabric](fpga/fabric/) has a separate configuration interface.

Run `make fpga-rtl` to assemble the ROM and produce `outputs/fpga/opennpu.sv` locally. The source includes the default packed INT8 lane. Pick a top below. All compute paths use [four synchronous byte banks](fpga/scratch_bram.sv). Reads hold until the consuming engine advances. The compiled host and FPGA designs use the same handshake.

- [opennpu_device](opennpu_device.sv) connects a relocatable PCIe register aperture to the compute engine, AXI4 master and one digital peer port. Its [control plane](pcie/README.md) exposes counters, completion, an interrupt level and a bounded 38-bit memory window.
- [opennpu_axi](fpga/opennpu_axi.sv) connects the external memory window to a [64-bit AXI4 master](fpga/axi_master.sv). Use one clock domain, a common reset and an external memory controller. Transfers have one beat, one outstanding address and independent AW and W handshakes. Read errors, missing RLAST and write errors fault the DMA.
- [opennpu_board](fpga/opennpu_board.sv) runs from a 25 MHz clock, active-low reset and 115200 baud UART. The [staging memory](fpga/staging_ram.sv) is a single synchronous port shared between upload, the descriptor loader and DMA. The serial interface selects one of the instantiated engines. Each has an independent descriptor queue, DMA engine, RV32 monitor and scratchpad. Each context has its own staging RAM. A context switch requires the selected core to be idle.
- `make oncc-fpga-test` drives both tops with the same fused projection. `make bram-test` checks stalls, reset, all byte lanes and wide reductions at the top of memory.

## Top levels

- `opennpu` has one full-duplex peer port, external byte DMA and eight 32-bit descriptor fields. [The command ISA](../docs/specifications/npu-isa/README.md) defines all nine operations. `make peer-test` wires two chips together and checks actual result bytes. The node topology test separately connects 120 pairs of directional links. A complete 15-port physical chip is pending.
- [evaluation](fpga/evaluation.sv) connects the chip to a [38-bit memory window](memory/external_dma.sv) with 64-bit data, byte masks and acknowledged requests. Set a stable window base and an eight-byte-aligned capacity before issue. Completion waits for the final write response. This is the digital boundary for an external memory adapter.
- [opennpu_pcie](pcie/endpoint.sv) wraps the chip with a [transaction-layer BAR](pcie/README.md) and four SRAM banks. This standalone top is tested independently of the Virtio transport used by MacVM.
- [opennpu_board](fpga/opennpu_board.sv) receives the [serial image](fpga/TRANSFER.md) directly on RX. Use `make uart-test` to clock transfers, start the chip and verify the TX response.
- [rack_switch](switch/rack_switch.sv) implements one eight-port posted-write switch. Its ports serve separate PCIe roots. Queue storage and transaction sources are supplied by the surrounding test system.

## Compile

`make firmware compile` assembles the control ROM and compiles the ordered [file list](files.f) with a profile and one packed implementation. The native output is a clocked RTL object for verification. The analytical [bandwidth counter](../tools/design/studies/bandwidth_budget.sv) is excluded from that file list. `make fpga-eval` runs the [evaluation suites](../tools/fpga-downloader/README.md). Native FPGA images are generated locally. HBM and PCIe PHYs, timing closure and physical board validation remain pending.
