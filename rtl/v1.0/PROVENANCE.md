# ULX3S verification image

Open-NPU contributors, v1.0. Original structural integration of the earlier tagged RTL. The 8 × 8 array comprises eight array_row modules. ulx3s.sv uses the v0.1 projection example as a fixed input ROM, with independent expected output bytes. No external cores, generated vendor logic or physical primitives. Board pin assignments are facts from the [ULX3S v2.0 constraints](https://github.com/emard/ulx3s/blob/master/doc/constraints/ulx3s_v20.lpf).

Run `make fpga` using the in-tree C++17 Verilog compiler. fpga/src/core/selftest.cpp checks normal execution, injected corruption and recovery. No physical qualification has been performed.

The shared npu_soc module connects the RV32 controller, firmware ROM, queue and data path in RTL. Build the ROM from firmware/src/core/monitor.S using make firmware. The original C++ assembler emits the monitor_rom module before Verilog compilation. Use make mutation for ROM and tensor-lane sensitivity checks.
