# FPGA evaluation and serial downloader

The FPGA app and CLI expose the same portable tests. `make fpga-eval` runs all three evaluation suites. The [evaluation top](../../rtl/fpga/evaluation.sv) drives a 64-bit, byte-masked memory port, with a 38-bit byte address, one outstanding request and an explicit response. Board adapters must deliver in-order responses and hold data until the receiving side is ready.

| Evaluation platform | Portable checks | Physical work outstanding |
|---|---|---|
| [AMD Versal Premium VPK180](https://www.amd.com/content/dam/en/documents/products/adaptive-socs-and-fpgas/boards-kits/product-briefs/2504082-vpk180-product-brief.pdf) | `make eval-vpk180` checks the DMA window, direct peer traffic and serial loader | Map VP1802 clocks, UART pins, LPDDR4 and transceivers |
| [Altera Agilex 7 M-Series HBM2e](https://www.altera.com/solutions/data-center/ai-inference) | `make eval-agilex7` checks address limits, masked SRAM bursts and BAR transactions | Connect the memory port to the HBM2e interface and qualify PCIe |
| [Synopsys HAPS-200](https://www.synopsys.com/verification/emulation-prototyping/prototyping/haps-200.html) | `make eval-haps200` checks chip-to-chip results, arbitration and full-rack traffic | Select the system configuration, map partitions and validate inter-FPGA timing |

All cases use the OpenNPU compiler. No evaluation board has been programmed. The 12 GiB and 32 GiB address tests probe aperture arithmetic. The 80 GB and 160 GB windows are product targets.

## FPGA RTL and job images

`make fpga-rtl` produces `outputs/fpga/opennpu.sv` with the assembled monitor and the default profile. Select `opennpu_board` for the self-contained UART design or `opennpu_axi` for a 64-bit AXI memory controller. Both use a clocked scratchpad. `make oncc-fpga-test` builds a serial projection image at `build/projection.bin`, reads the output over TX and exercises the AXI master with independent address and data stalls. The image contains commands and input data. Physical FPGA configuration requires a separate bitstream.

## Serial exchange

`make uart-test` tests the complete serial path with the [board RTL](../../rtl/fpga/opennpu_board.sv). Use the following operations on a board already configured with that top. The upload replaces bytes at the start of staging RAM. Download requires a new file. See the [image layout](../../rtl/fpga/TRANSFER.md).

```sh
export FPGA_PORT=/dev/cu.usbserial
FPGA_MODE=upload FPGA_FILE=job.bin make transfer
FPGA_MODE=run make transfer
FPGA_MODE=download FPGA_FILE=result.bin FPGA_BYTES=65536 make transfer
```

## ULX3S fixed bring-up fixture

The [structural top](../../examples/fpga/ulx3s/ulx3s.sv) connects a RISC-V controller, firmware ROM, a fixed five-descriptor queue, scratch RAM, 64 MAC lanes, vector addition, requantization and output comparison. The scriptable [emulator](../../simulator/emulator/README.md) runs other inputs. The board top deliberately uses one repeatable known-answer vector.

`make fpga` compiles the hardware with our [Verilog compiler](../../verilog/README.md) and executes the top through the C++ backend. A clean run takes 295 modeled cycles after reset. A second run flips a stored result bit. A third verifies recovery. The output sequence must be A5, E1, A5 in hexadecimal.

| LED byte | Meaning |
|---|---|
| 01 | Waiting for all six output bytes |
| A5 | Correct sequence and values |
| E1 | Firmware trap, wrong address or wrong byte |

The [candidate constraints](../../examples/fpga/ulx3s/ulx3s.lpf) target the 25 MHz clock, active-low button and eight LEDs. Confirm the board revision and reset wiring before use. The intended procedure is to hold reset low over a clock edge, release it and check the LED byte. Capture the device revision, bitstream digest, achieved timing, measured output and reset behavior for a hardware report.

**Physical verification pending.** The [native compiler](../fpga-compiler/README.md) currently targets Series-7 examples. ULX3S needs an ECP5 backend and physical testing. Asynchronous memory reads, combinational division and the input mux network require resource and timing studies. The HDL translator models two-state logic and cannot detect unknown-state startup issues.
