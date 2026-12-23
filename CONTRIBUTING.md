# Independent implementation

Develop functional hardware and software from published specifications, papers, mathematical definitions and project-authored design notes. Do not copy, translate, wrap or import third-party cores, including open-source CPU, accelerator, controller and interconnect RTL. The same rule covers vendor-generated functional IP. Maintain independent verification models.

Build the Verilog compiler, emulator and EDA tools independently in C++. Swift supplies the UI. General-purpose host compilers and build utilities are allowed. Do not invoke external EDA tools. FPGA LUTs, registers, block RAM and DSP multipliers are permitted physical primitives. Keep device-specific mapping in isolated wrappers and provide portable SystemVerilog behavior for verification.

Every hardware package must include a PROVENANCE.md alongside its sources. Record the following information before merging.

- Identify the package, covered files, authors and design revision.
- List public references with versions and relevant sections, and identify original design decisions.
- Describe derivations, generators, generation commands and any physical primitives.
- State whether any third-party implementation material was used and flag unresolved provenance for review.
- Link the independent tests, formal properties, tool versions, reproduction commands and review record.

Run `make test` and update the executable examples and specifications together when changing command semantics. Include a failing case for each corrected defect.

See [LICENSE.md](LICENSE.md) for the non-commercial terms. Keep the Miira submodule read-only.
