# ASIC feasibility limits

`make budget` reports the maximum cycle duration, area and energy per MAC lane that the architecture could afford. These are constraints. No technology library, synthesized netlist, routed layout or measured power is available.

The default scenarios assume 600 mm² total area and 400 W, allocating half of each to compute. These are explicit hypothetical ceilings. At 1.2 GHz each path has at most 833.33 ps before clock uncertainty. Divide 300 million µm² by lane count for the average compute area allowance. Divide 200 W by the full-rate MAC/s and convert J to pJ to obtain the per-MAC energy allowance. The remaining area and power must cover SRAM, links, control, packaging interfaces and other overheads. No allowance implies a feasible implementation.

Use `build/budget 208 64 1.2 4 400 600 0.5` to change cluster count, square side, GHz, TB/s, W, mm² and compute fraction. Compare the balance in operations per byte with the [cold GEMM assumptions](../research/README.md). Physical verification requires an independently implemented mapping, timing, layout and power flow and suitable technology data. That gate remains pending.
