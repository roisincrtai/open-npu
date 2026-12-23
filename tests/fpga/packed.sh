#!/bin/sh
set -eu
profile=tools/fpga-compiler/fabrics/packed.fabric
for bits in 1 1.58 3 4 8 16 32; do
    echo "Testing packed $bits"
    name=test_product_$(echo "$bits" | tr . _)
    source_file=rtl/compute/packed/$bits.sv
    PATH=/nonexistent build/onfpga bitstream --top product --name "$name" --fabric "$profile" "$source_file"
    PATH=/nonexistent build/onfpga unpack --name "$name" --fabric "$profile"
    PATH=/nonexistent build/npu-vlog "$source_file" "outputs/fpga/$name/configured.sv" >build/fpga/packed.hpp
    "$CXX" -std=c++17 -O0 -UNDEBUG -Ibuild/fpga tests/fpga/packed.cpp -o build/fpga/packed
    build/fpga/packed
done
