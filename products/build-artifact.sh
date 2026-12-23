#!/bin/sh
# Run from the project root after building the host compiler tools.
set -eu
umask 077
mkdir -p build/artifacts
out=$(mktemp -d build/artifacts/rtl-v1-XXXXXXXX)
build/npu-profile > "$out/profile.sv"
build/generate "${NPU_PRECISION:-8}" > "$out/product.sv"
build/npu-as < firmware/src/core/monitor.S > "$out/monitor.sv"
LC_ALL=C
export LC_ALL
build/npu-vlog "$out/monitor.sv" rtl/v*/*.sv "$out/profile.sv" "$out/product.sv" > "$out/rtl.hpp"
"${CXX:-c++}" -std=c++17 -O2 -DOPENNPU_PROFILE -I"$out" -Iemulator/src/core -Idriver/linux/include -Ifirmware/src/core \
    simulator/src/core/server.cpp simulator/src/core/rtl.cpp emulator/src/core/validate.cpp -o "$out/npu-rtld"
"$out/npu-rtld" --probe > "$out/manifest.txt"
cat "$out/manifest.txt"
echo "ARTIFACT $out/npu-rtld"
