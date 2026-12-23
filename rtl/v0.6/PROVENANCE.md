# Product arithmetic

Open-NPU contributors, v0.6. float_cast.sv uses upper-half truncation with nearest-even correction, preserving signed infinities and quieting NaNs. products/src/core/generate.cpp derives specialized dot-product RTL directly from positional radix packing and modular arithmetic. No external cores or primitives. Run `make products` with C++17 for all six configurations and conversion boundaries. Independent silicon review pending.
