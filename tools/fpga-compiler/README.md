# onfpga

`onfpga` is a standalone C++17 compiler for OpenNPU's programmable logic fabric. It reads SystemVerilog through the project [Verilog front end](../../verilog/README.md). Synthesis can export portable LUT and register RTL without choosing a board. Placement, routing and bit generation target a specific fabric geometry.

An `.onbits` file configures the [OpenNPU fabric](../../rtl/fpga/fabric/) over its synchronous serial port. A physical board requires the fabric itself to be implemented first. The compiler has no native AMD Versal PDI, Agilex or HAPS device backend. The [VPK180 example](../../rtl/fpga/vpk180/) exercises the board's switch and LED signal interface in RTL. Pin constraints, physical routing, timing closure and board bring-up are pending. Do not send these files to a vendor configuration port.

## Build and run

From the repository root, use a C++17 compiler and Make. The compiler runs without LLVM, a vendor SDK or an external EDA executable.

```sh
make -j4 fpga-compiler
build/onfpga synth --top tensor_lane rtl/compute/tensor_lane.sv
profile=tools/fpga-compiler/fabrics/gpio8.fabric
build/onfpga bitstream --top accumulate --name demo --fabric "$profile" rtl/fpga/vpk180/accumulate.sv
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

The placer is heuristic. Overfull rows, routing congestion, incompatible RAMs and insufficient depth fail compilation. The compiler bounds graph expansion at 300,000 nodes and profiles at one million sites. Generated RTL can contain buses wider than the local simulator's 64-bit limit. For wide configurations use `unpack` for functional checks. The current flow covers individual chip blocks and hierarchies. Full-chip mapping still needs further memory support, including the asynchronous scratchpad and descriptor bypass, and a larger routing architecture.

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
