# VPK180 GPIO evaluation

OpenNPU contributors, ONFAB1 revision 1. The [GPIO wrapper](gpio.sv) uses the switch and LED names in AMD's [VPK180 Evaluation Board User Guide, UG1582, User I/O](https://docs.amd.com/r/en-US/ug1582-vpk180-eval-bd/User-I/O). The [accumulator](accumulate.sv) is an original four-bit arithmetic test. Its inputs split into two unsigned two-bit factors. The display accumulates their product modulo 16. The serial loader clears feedback before the first step.

Both designs are handwritten. No third-party functional RTL, vendor-generated IP, physical primitives or vendor tools were used. The four switch inputs are driven synchronously in the [testbench](../../../tests/fpga/check.cpp). A board implementation needs a clock source, switch synchronization, configuration host and package constraints. The [OpenNPU image](../../../tools/fpga-compiler/README.md) targets the programmable fabric. AMD describes its device boot image separately in [AM011, Boot Image](https://docs.amd.com/r/en-US/am011-versal-acap-trm/Boot-Image).

Run `make fpga-compiler-test` with the project RTL compiler and a C++17 host compiler. Initial review used GCC 16.2.0 and compared the GPIO pins against the source RTL, LUT-mapped RTL, generated LUT4 fabric and an arithmetic oracle. Formal properties and physical board tests remain pending.
