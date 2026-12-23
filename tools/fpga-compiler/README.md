# onfpga

The standalone C++17 toolchain reads SystemVerilog with the [OpenNPU front end](../../verilog/README.md). `onfpga synth` produces portable LUT, register and memory logic. `onfpga-device` consumes that netlist, a target architecture, device data and pin assignments. A board change within the supported architecture can reuse the same synthesis output.

## Native device flow

```sh
make fpga-synth
make FPGA_PROFILE=examples/fpga/nexys-video/target.mk fpga-native-test
make FPGA_PROFILE=examples/fpga/nexys-a7/target.mk fpga-native-test
```

The default top is [opennpu_board](../../rtl/fpga/opennpu_board.sv) with the compiled monitor, INT8 lane selection, command queue, tensor array, DMA, synchronous scratchpad and UART staging memory. Its peer inputs are tied inactive. This build excludes the external AXI memory interface and physical host and network links.

* `make fpga-synth` takes `FPGA_TOP`, `FPGA_DESIGN` (output name) and `FPGA_SOURCES` (ordered sources). The defaults build the serial chip in `outputs/fpga/opennpu_board/`. Check `run.status` before reusing a netlist.
* `make fpga-native` takes `FPGA_FAMILY`, `FPGA_DB`, `FPGA_PINS`, `FPGA_NETLIST` and `FPGA_RUN`. Set them directly with a local database or use an [example profile](../../examples/fpga/). Profiles contain Make settings and optional data preparation. No package is selected by default. A pins file has one logical bit name and package pin per line. Use `clk` for the clock and indexed bit names such as `rx[0]` for other signals. Supply each port and pad once.
* `make fpga-native-test` runs the physical flow and the [serial chip regression](../../tests/fpga/native.cpp). Use `fpga-native` for other top modules. `make fpga-chip-test` checks the default netlist before placement without downloading data.
* The [ONNET reader](src/physical/read.cpp) validates drivers, topological order and LUT inputs. The [placer](src/physical/place.cpp) relaxes wire lengths with fixed memory and I/O anchors, then partitions available sites by capacity. The [router](src/physical/route.cpp) grows trees backwards from each sink, reroutes contested nets, and checks continuity and exclusive track ownership. The objective uses distance and congestion. Timing analysis remains open.
* The [Series-7 mapper](src/targets/series7/map.cpp) packs single-consumer next-state LUTs with flip-flops. It divides memories across RAMB18E1 sites with high-address selection held on stalled reads. It uses one global clock, LVCMOS33 I/O and a subset of the available routing resources. It uses LUTs for arithmetic. Other device architectures require their own resource mapping and frame encoding.
* The [image writer](src/targets/series7/image.cpp) encodes selected features, ECC, row padding and configuration packets. It reads the temporary binary back, compares all frame words and verifies packet CRCs. The mapper decodes each used routing selection and LUT from these frames before publishing `build/fpga/<run>.bin`. Run `build/onfpga-device verify-series7 DATABASE BINARY` to recheck packet integrity and device ID independently of the netlist.

The physical run writes `sites.place`, `wires.route`, `features.txt`, `configured.net` and `device.status` under `outputs/fpga/<run>/`. Require a successful exit and `verified` status. An interrupted or failed run can leave an older binary in place. The post-map test uses decoded LUT contents, checked route selections and the mapper’s register, RAM and port bindings. It compares all nine output bits with compiled RTL each cycle. This check cannot establish electrical behavior, clock limits, correct device startup or on-board operation.

## Programmable fabric

An `.onbits` file configures the [OpenNPU fabric](../../rtl/fpga/fabric/) over its synchronous serial port. A physical board requires the fabric itself to be implemented first. The [VPK180 example](../../examples/fpga/vpk180/) exercises switch and LED signals in RTL. Native Versal PDI, Agilex and HAPS implementations remain pending. Never send an `.onbits` image to a device configuration port.

### Build and run

From the repository root, use a C++17 compiler and Make. The compiler runs without LLVM, a vendor SDK or an external EDA executable.

```sh
make -j4 fpga-compiler
build/onfpga synth --top tensor_lane rtl/compute/tensor_lane.sv
profile=tools/fpga-compiler/fabrics/gpio8.fabric
build/onfpga bitstream --top accumulate --name demo --fabric "$profile" examples/fpga/vpk180/accumulate.sv
build/onfpga unpack --name demo --fabric "$profile"
build/onfpga fabric --name demo --fabric "$profile"
make fpga-compiler-test
```

For a hierarchical design, pass one module per file in child-first order.

```sh
profile=tools/fpga-compiler/fabrics/row.fabric
build/onfpga bitstream --top array_row --fabric "$profile" rtl/compute/tensor_lane.sv rtl/compute/array_row.sv
build/onfpga unpack --name array_row --fabric "$profile"
```

Each design command executes through the named stage. The run name defaults to the top module. Use a distinct name per concurrent run. Text artifacts go under `outputs/fpga/<name>/`. Executables and binary images go under `build/`.

| Command | Result |
|---|---|
| `synth` | `logic.net` with numbered nets, LUT contents, state and RAM ports, plus `mapped.sv` with the original ports |
| `place` | `sites.place` with row, lane, LUT or relay, net and fixed RAM sites |
| `route` | `wires.route` with selector values and destination routes, checked against the synthesized graph |
| `bitstream` | `build/fpga/<name>.onbits` containing raw scan bits |
| `unpack` | `configured.sv` reconstructed from the binary and geometry, independent of the source and routing reports |
| `fabric` | `fabric.sv` containing the configurable hardware, scan controller and RAMs for a geometry |

Check the exit status. `run.status` records the last completed design stage or marks an interrupted compilation incomplete. Files from a previous later stage may remain on disk. `unpack` rejects a run marked incomplete or stopped before bit generation. It checks length, padding and selector range. The raw format has no embedded device identity or checksum. Always keep the matching profile with the image.

## Synthesis and physical resources

The front end accepts the project's unsigned, single-clock [RTL dialect](../../verilog/README.md). The [expression pass](src/core/expression.cpp) lowers selects, muxes, bitwise and logical operators, comparisons, shifts, add/subtract, multiply, unsigned division and remainder. Use explicit widths and guard zero divisors. Ordered nonblocking writes become priority muxes. Small power-of-two register files of up to 32 entries use flip-flops and read multiplexers. Larger banks require a dedicated synchronous read register, one write port and a power-of-two depth. Use valid in-range addresses. A simultaneous read and write returns the old word.

The [mapper](src/core/netlist.cpp) absorbs upstream gates into LUT cuts, evaluates truth tables, removes redundant pins and shares equal nodes. Use `--lut 3` through `--lut 6` to constrain cut size. The default is six or the selected fabric's LUT size. Each LUT input can select any lane of the previous row or a global signal. [Placement](src/core/place.cpp) assigns levels in reverse dependency order and reserves forwarding LUTs for live nets. [Routing](src/core/route.cpp) selects the tracks, traces every connection back to the original net and verifies truth tables and destination pins.

The placer is heuristic. Overfull rows, routing congestion, incompatible RAMs and insufficient depth fail compilation. The compiler bounds graph expansion at 3,000,000 nodes and profiles at one million sites. Generated RTL can contain buses wider than the local simulator's 64-bit limit. For wide configurations use `unpack` for functional checks. Large asynchronous memories remain unsupported. A tied-off memory path can be pruned only if none of its outputs reaches a live LUT, register, memory port or top-level output. The [command bank](../../rtl/control/command_bank.sv) separates the first-write bypass from the registered RAM read.

## Fabric and image format

A profile is one whitespace-separated record. Dimensions count individual bits except for the row, lane, LUT input and bank counts.

```text
ONFAB1 rows lanes input_bits feedback_bits output_bits lut_inputs
ONFAB2 rows lanes input_bits feedback_bits output_bits lut_inputs banks address_bits word_bits
```

All numbering starts at zero. Input and output ports follow lexical name order with each bus least-significant bit first. The clock is separate. The netlist records the exact state order. Readback buses wider than 64 bits split into words such as `pins_0000`, `pins_0001` with the lowest word first.

* Tracks start with the previous row's lanes, grounded at row zero, then input bits, feedback bits and each bank's registered data. Selector width is the ceiling of log₂ of the track count, at least one bit.
* Destinations select from the last row's tracks. Order is feedback, outputs, then each RAM's read enable, read address, write enable, write address and write data. Spare destinations select zero.
* Each site stores one selector per LUT input and a table of 2ᵏ bits. Pin zero is the least-significant address bit. A relay forwards pin zero.
* The [encoder](src/core/bitstream.cpp) sends rows and lanes in descending order. Each site sends table bits first, then selectors from pin k−1 down to zero. Destination selectors follow in reverse order. Fields and bytes are MSB first. Ignore low padding bits in the last byte.
* Assert `begin_load` for a rising edge. Deassert it and shift exactly the reported number of bits on rising edges with `cfg_valid` high. Gaps are allowed. Pulse `cfg_commit` with `cfg_valid` low. Wait for `active`, then assert `step` for each functional edge. Invalid transfers raise `fault` until the next `begin_load`. Feedback clears on load. RAM contents persist and must be initialized before reading.

The `gpio8` profile uses 64 LUT6 sites with six four-bit selectors each and eight four-bit destinations. Its 5,664 bits occupy 708 bytes. The `staging` profile uses 620 bits in 78 bytes with four padding bits.

## Verification

[Integration tests](../../tests/fpga/run.sh) run the compiler with an empty executable search path. They clock physical scan signals on the handwritten GPIO fabric and the generated LUT4 and memory fabrics. Larger tests use the [decoder](src/core/decode.cpp) to reconstruct RTL from the image and compile it with `npu-vlog`. The two methods exercise different parts of the flow.

| Test | Scope |
|---|---|
| [GPIO and tensor lane](../../tests/fpga/check.cpp) | All 256 accumulator state and switch pairs, stalls, load faults, recovery and 4,096 tensor cycles |
| [RAM](../../tests/fpga/memory.cpp) and [scratchpad](../../tests/fpga/scratch.cpp) | All 65,536 staging addresses, disabled writes and 4,096 cycles on four banks |
| [Tensor row](../../tests/fpga/row.cpp) | Eight connected lanes over 1,024 cycles |
| [Control CPU](../../tests/fpga/cpu.cpp) | Assembled monitor, backpressure and 240 RV32 multiplication and division cases |
| [Packed products](../../tests/fpga/packed.sh) | 1, 1.58, 3, 4, 8, 16 and 32 bits, 1,024 cycles per image |

These checks cover digital behavior. They make no claims about physical clock rate, power or device fit.
