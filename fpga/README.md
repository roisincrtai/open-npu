# ULX3S 85F bring-up

The [structural top](../rtl/v1.0/ulx3s.sv) connects a RISC-V controller, firmware ROM, a fixed five-descriptor queue, scratch RAM, 64 MAC lanes, vector addition, requantization and output comparison. The scriptable [emulator](../emulator/README.md) runs other inputs. The board top deliberately uses one repeatable known-answer vector.

`make fpga` compiles the hardware with our [Verilog compiler](../verilog/README.md) and executes the top through the C++ backend. A clean run takes 207 modeled cycles after reset. A second run flips a stored result bit. A third verifies recovery. The output sequence must be A5, E1, A5 in hexadecimal.

| LED byte | Meaning |
|---|---|
| 01 | Waiting for all six output bytes |
| A5 | Correct sequence and values |
| E1 | Firmware trap, wrong address or wrong byte |

The [candidate constraints](ulx3s.lpf) target the 25 MHz clock, active-low button and eight LEDs. Confirm the board revision and reset wiring before use. The intended procedure is to hold reset low over a clock edge, release it and check the LED byte. Capture the device revision, bitstream digest, achieved timing, measured output and reset behavior for a hardware report.

**Physical verification pending.** No FPGA mapping, placement, routing, timing closure, bitstream generation or board test is claimed. The independent physical toolchain remains work to do. Asynchronous memory reads, combinational division and the input mux network require resource and timing studies. The HDL translator models two-state logic and cannot detect unknown-state startup issues.
