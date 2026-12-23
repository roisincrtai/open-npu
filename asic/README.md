# ASIC feasibility limits

`make budget` reports the maximum cycle duration, area and energy per MAC lane that the architecture could afford. These are constraints. No technology library, synthesized netlist, routed layout or measured power is available.

The default scenarios assume 600 mm² total area and 400 W, allocating half of each to compute. These are explicit hypothetical ceilings. At 1.2 GHz each path has at most 833.33 ps before clock uncertainty. Divide 300 million µm² by lane count for the average compute area allowance. Divide 200 W by the full-rate MAC/s and convert J to pJ to obtain the per-MAC energy allowance. The remaining area and power must cover SRAM, links, control, packaging interfaces and other overheads. No allowance implies a feasible implementation.

Use `build/budget 208 64 1.2 4 400 600 0.5` to change cluster count, square side, GHz, TB/s, W, mm² and compute fraction. Compare the balance in operations per byte with the [cold GEMM assumptions](../research/README.md). Physical verification requires an independently implemented mapping, timing, layout and power flow and suitable technology data. That gate remains pending.

## v2.0 A100-class study

`make a100` evaluates six matched cold INT8 matrix shapes. The v2.0 RTL dispatcher assigns 64 × 64 output tiles in row-major order to 64 clusters. Each cluster hypothetically finishes its tile in K cycles. It accepts a new tile on the completion cycle. One descriptor can issue per cycle and a blocked issue retains its index. The test compares event-by-event RTL dispatch against an independent closed form. No K splitting, startup, drain or operand distribution costs are included.

The latency estimate takes the larger of scheduled compute time at 1.2 GHz and compulsory external traffic divided by 2 TB/s. This assumes perfect overlap. The GPU column uses the larger of the arithmetic and bandwidth floors from the [A100 SXM 80 GB data sheet](https://www.nvidia.com/content/dam/en-zz/Solutions/Data-Center/a100/pdf/nvidia-a100-datasheet-us-nvidia-1758950-r4-web.pdf). It assumes 624 dense INT8 TOPS and 2.039 TB/s. It does not time an NVIDIA device. The two columns describe limits under different assumptions and cannot establish a speedup.

## v3.0 H100-class study

`make h100` replays the same six shapes with 208 clusters and 32 abstract 125 GB/s channels. Burst i maps to channel i modulo 32. Each channel accepts 625 bursts of 128 bytes every 768 cycles at the assumed clock. The endpoint test also concentrates all 32 bursts of a 4 KiB transfer on one channel. This takes 40 service cycles compared with two when striped. These are service-time bounds. No refresh, signaling, transaction startup or contention costs beyond the modeled channel are included.

The [H100 SXM specification](https://www.nvidia.com/en-us/data-center/h100/) gives 3.35 TB/s and 3,958 sparse INT8 TOPS. We use 1,979 dense TOPS as the comparison ceiling. At M = 512 and N = K = 4096 the model assigns 512 tiles over three waves. Only 96 of 208 clusters receive work in the final wave. It projects 1,664.85 useful TOPS. At M = 1, output parallelism uses only 64 clusters and memory limits the estimate to 7.99 TOPS.
