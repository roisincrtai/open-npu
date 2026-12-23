# FPGA targets

Compile the [serial chip](../../rtl/fpga/opennpu_board.sv) once and apply a target profile to its netlist. Run these commands from the repository root.

```sh
make fpga-synth
make FPGA_PROFILE=examples/fpga/nexys-video/target.mk fpga-native-test
make FPGA_PROFILE=examples/fpga/nexys-a7/target.mk fpga-native-test
```

`make fpga-retarget-test` runs both examples and checks that the verifier rejects a mismatched device ID. The first run uses curl to fetch the [pinned device data](series7/PROVENANCE.md). Subsequent runs verify the local cache. No board is programmed.

| Profile | Device | Image | Frames | Bytes |
|---|---|---|---:|---:|
| [Nexys Video](nexys-video/target.mk) | XC7A200T-SBG484-1 | `build/fpga/nexys-video.bin` | 24,060 | 9,729,148 |
| [Nexys A7](nexys-a7/target.mk) | XC7A100T-CSG324-1 | `build/fpga/nexys-a7.bin` | 9,448 | 3,824,284 |

The default INT8 build produced 54,790 logical LUTs, 5,859 registers and 13 memories. Splitting the memories into 128 RAMB18 sites adds selection logic. Local LUT and register packing saved 4,947 sites. Both runs placed 56,360 logic cells. The [UART check](../../tests/fpga/native.cpp) compared outputs against compiled RTL over 1,260,778 clocks per image, covering profile queries, a signed matrix product, an invalid command and recovery.

Both fixtures assume a 25 MHz external clock, active-low reset and 115200 baud UART. The clock reaches a global buffer through ordinary routing. The frequency is an input assumption. Timing, I/O behavior, startup and hardware operation have yet to be verified. See the [Video pin map](nexys-video/PROVENANCE.md) and [A7 pin map](nexys-a7/PROVENANCE.md). Treat the images as experimental.

## Additional native tests

`make fpga-full-test` runs both suites below and reopens every binary in a fresh decoder process. `make fpga-readback-test` repeats this file check without placement or routing. It reads generated files on disk. Board readback still requires hardware.

`make fpga-device-suite` includes the two UART targets, [audit regressions](../../tests/fpga/audit.sh), a delay-budget test, five [scan configurations](nexys-video/scan.pins) and a two-core UART design. The two-core design uses 112,801 logic sites and 320 RAMB18 sites. The dual-core UART test checks 2,497,678 clock edges and switches between independent staging banks.

`make fpga-precision-test` builds and routes the compute top seven times. Each image contains the selected packed lane along with the INT8 tensor and wide arithmetic paths. A [gate-level test](../../tests/fpga/scan.cpp) drives the decoded configuration through the scan interface. The use of scan pins leaves the physical PCIe, DRAM and peer connections outside this test.

## Other targets

To use another supported package, provide a matching database and a pin map. Give each run a distinct name. The [compiler guide](../../tools/fpga-compiler/README.md) describes the interface and constraints.

```sh
make fpga-native FPGA_FAMILY=series7 FPGA_DB=outputs/device/my-part \
    FPGA_PINS=examples/fpga/my-board/board.pins FPGA_RUN=my-board
```

A new architecture needs a resource mapper, routing graph and configuration encoder. [VPK180](vpk180/) and [ULX3S](ulx3s/) contain RTL checks. Their native device backends are pending.
