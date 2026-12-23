# Streaming compute lanes

Open-NPU contributors, v0.3. tensor_lane.sv and vector_lane.sv implement independently derived signed products, stationary accumulation, operand capture and modular addition. No external implementations or physical primitives. emulator/src/core/tile.hpp wires 64 identical lanes. Run `make tile` with the in-tree compiler and C++17 for edge masks, stalls, partial sums and overflow. Physical review pending.
