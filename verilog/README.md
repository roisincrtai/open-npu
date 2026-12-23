# Open-NPU Verilog compiler

`build/npu-vlog rtl/v0.2/*.sv > build/units.hpp` compiles project-authored RTL into C++17 structs. Call eval() after setting inputs, then edge() once per rising clock. All enabled register writes sample the old state. Last enabled write wins. Internal state is initialized to zero in emulation. Reset and firmware must initialize any state that hardware reads.

Supported subset for trusted repository sources only

- One module per matching file, one statement per line. Unsigned scalar and packed nets up to 64 bits. Unpacked zero-based register arrays with checked indexing.
- Declare inputs and outputs first. List combinational wires in dependency order. Use constant bit selects, unsigned arithmetic, comparisons, shifts within width, and conditional expressions. Use explicit 32-bit intermediates and 64-bit literals for extended products. Parenthesize mixed expressions with C++ precedence in mind.
- One positive-edge block with guarded nonblocking writes. Compose modules using the emulator harness. No timing delays, X/Z propagation, arbitrary language support, synthesis or device mapping.

The compiler is a source translator for a constrained dialect. It does not validate general Verilog semantics or isolate untrusted programs. The native C++ compiler is the host backend.
