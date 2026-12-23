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

The default INT8 build produced 54,716 logical LUTs, 5,850 registers and 13 memories. Splitting the memories into 128 RAMB18 sites adds selection logic. Local LUT and register packing saved 4,938 sites. Both runs placed 56,286 logic cells. The [UART check](../../tests/fpga/native.cpp) compared outputs against compiled RTL over 1,213,038 clocks per image, covering a signed matrix product, an invalid command and recovery.

Both fixtures assume a 25 MHz external clock, active-low reset and 115200 baud UART. The clock reaches a global buffer through ordinary routing. The frequency is an input assumption. Timing, I/O behavior, startup and hardware operation have yet to be verified. See the [Video pin map](nexys-video/PROVENANCE.md) and [A7 pin map](nexys-a7/PROVENANCE.md). Treat the images as experimental.

## Other targets

To use another supported package, provide a matching database and a pin map. Give each run a distinct name. The [compiler guide](../../tools/fpga-compiler/README.md) describes the interface and constraints.

```sh
make fpga-native FPGA_FAMILY=series7 FPGA_DB=outputs/device/my-part \
    FPGA_PINS=examples/fpga/my-board/board.pins FPGA_RUN=my-board
```

A new architecture needs a resource mapper, routing graph and configuration encoder. [VPK180](vpk180/) and [ULX3S](ulx3s/) contain RTL checks. Their native device backends are pending.
