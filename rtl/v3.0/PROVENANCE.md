# Burst service model

Open-NPU contributors, v3.0. Original rational-rate credit accumulator derived from 125 GB/s divided by 128 bytes and 1.2 GHz. The channel models service capacity only. It does not instantiate an HBM controller or PHY. Run `make h100` for six workload checks and a deliberately skewed memory mapping. C++17 and the project Verilog compiler are the only hardware model build requirements. Physical validation pending.

The original fpga_uart staging interface derives its 217-clock bit period from 25 MHz / 115200 baud. See [the protocol](TRANSFER.md). Run make uart-test to exercise the translated module. No third-party logic or primitives are included. Board integration remains pending.

The chip.sv compute top integrates the v1.0 SoC, eight 256-word command banks, an issue gate and hardware performance counters. Its interface follows the project command ABI. The command store accepts one complete descriptor per edge and freezes on the last beat. Original RTL with no external IP. Verify with make soc mutation artifact-test.

The rack switch uses pcie_ntb.sv and rack_arbiter.sv. The project-specific posted-write mailbox map and arbitration logic are original. The [Linux NTB overview](https://docs.kernel.org/driver-api/ntb.html) describes multi-root memory windows. No vendor IP or physical PCIe controller is included. Run make network for route, isolation and fairness tests.
