# ULX3S fixed test

OpenNPU contributors, v3.0 fixture. The [handwritten top](ulx3s.sv) connects a fixed command stream and an independent output comparator to the [portable chip](../../../rtl/PROVENANCE.md). The [candidate LPF](ulx3s.lpf) records a 25 MHz clock, reset and status pins. Board revision and electrical assignments require confirmation. No vendor primitives or third-party functional RTL are included.

Run `make fpga` with the project RTL compiler. The [self-test](../../../tools/fpga-downloader/src/core/selftest.cpp) checks normal operation, error injection and reset recovery. Software review used GCC 16.2.0. Physical implementation, timing, formal proof and hardware review remain pending.
