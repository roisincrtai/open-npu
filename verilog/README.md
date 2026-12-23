# Open-NPU Verilog compiler

For the chip use `make firmware compile`. The `--native` backend lowers the assembled ROM and RTL into a generated C11 translation unit. The host compiler produces a standalone `chip.o`. The C++ harness links its signal interface and drives clock edges. No hand-coded processor or tensor implementation is linked. The default header output is for component tests.

`build/npu-vlog rtl/compute/mac.sv rtl/compute/requant.sv > build/units.hpp` compiles project-authored RTL into C++17 structs. Call eval() after setting inputs, then edge() once per rising clock. All enabled register writes sample the old state. Last enabled write wins. Internal state is initialized to zero in emulation. Reset and firmware must initialize any state that hardware reads.

Supported subset for trusted repository sources only

- Object-like `` `define `` directives persist across ordered files. A trailing backslash continues the definition. Invoke the macro on a line by itself. The product generator uses this subset to instantiate independent serial engines and staging memories.
- One module per file. ANSI port lists may share a line. Use a separate line per clocked statement. Unsigned scalar and packed nets up to 64 bits. Unpacked zero-based register arrays with checked indexing.
- Declare inputs and outputs first. List combinational wires in dependency order. Use constant bit selects, unsigned arithmetic, comparisons, shifts within width, and conditional expressions. Use explicit 32-bit intermediates and 64-bit literals for extended products. Parenthesize mixed expressions with C++ precedence in mind.
- One positive-edge block with guarded nonblocking writes. Compile children before parents. Connect named ports to same-width nets. Evaluation repeats until forward references stabilize. It fails on nonconvergence after a bound derived from the number of combinational statements. Use acyclic combinational logic. No timing delays, X/Z propagation, arbitrary language support, synthesis or device mapping.

The compiler is a source translator for a constrained dialect. It does not validate general Verilog semantics or isolate untrusted programs. The native C++ compiler is the host backend.

Use the standalone **Compiler** app (`make compiler-ui`) to select trusted .v or .sv files and inspect generated C++ or diagnostics. On the command line use `build/npu compile path/to/source.v`. Outside macOS use `make compile` and `build/npu-vlog` directly. One example input is `module add(input [7:0] a,b, output [7:0] y); assign y=a+b; endmodule`.
