# ASIC feasibility limits

`make budget` reports the maximum cycle duration, area and energy per MAC lane that the architecture could afford. These are constraints. No technology library, synthesized netlist, routed layout or measured power is available.

The default scenarios assume 600 mm² total area and 400 W, allocating half of each to compute. These are explicit hypothetical ceilings. At 1.2 GHz each path has at most 833.33 ps before clock uncertainty. Divide 300 million µm² by lane count for the average compute area allowance. Divide 200 W by the full-rate MAC/s and convert J to pJ to obtain the per-MAC energy allowance. The remaining area and power must cover SRAM, links, control, packaging interfaces and other overheads. No allowance implies a feasible implementation.

Use `build/budget 208 64 1.2 4 400 600 0.5` to change cluster count, square side, GHz, TB/s, W, mm² and compute fraction. Compare the balance in operations per byte with the [cold GEMM assumptions](../research/README.md). Physical verification requires an independently implemented mapping, timing, layout and power flow and suitable technology data. That gate remains pending.

## v2.0 A100-class study

`make a100` evaluates six matched cold INT8 matrix shapes. The v2.0 RTL dispatcher assigns 64 × 64 output tiles in row-major order to 64 clusters. Each cluster hypothetically finishes its tile in K cycles. It accepts a new tile on the completion cycle. One descriptor can issue per cycle and a blocked issue retains its index. The test compares event-by-event RTL dispatch against an independent closed form. No K splitting, startup, drain or operand distribution costs are included.

The latency estimate takes the larger of scheduled compute time at 1.2 GHz and compulsory external traffic divided by 2 TB/s. This assumes perfect overlap. The GPU column uses the larger of the arithmetic and bandwidth floors from the [A100 SXM 80 GB data sheet](https://www.nvidia.com/content/dam/en-zz/Solutions/Data-Center/a100/pdf/nvidia-a100-datasheet-us-nvidia-1758950-r4-web.pdf). It assumes 624 dense INT8 TOPS and 2.039 TB/s. It does not time an NVIDIA device. The two columns describe limits under different assumptions and cannot establish a speedup.
