#!/bin/sh
set -eu
export NPU_MODEL=tiny-2G NPU_HBM_GB=2 NPU_CHIPS=4 NPU_PCI=10f0
export NPU_CORES=1 NPU_THREADS=1 NPU_MW=2000 NPU_CORE_MW=250 NPU_PRECISION=8
build() {
    report=$(sh tools/products/build-artifact.sh)
    echo "$report"
    binary=$(echo "$report" | awk '/^ARTIFACT /{print $2}')
    test -x "$binary"
    "$binary" --probe
}
build
base=$binary
"$base" --probe | grep 'cycles=117$'
export NPU_CORES=2 NPU_THREADS=2 NPU_PRECISION=1.58 NPU_MW=250
if "$base" --probe; then exit 1; fi
build
test "$binary" != "$base"
"$binary" --probe | grep 'packed=1.58' | awk -F'cycles=' 'NF==2 && $2>117{ok=1} END{exit !ok}'
for width in 1 3 4 16 32; do
    export NPU_PRECISION=$width
    build
    "$binary" --probe | grep -F "packed=$width "
done
echo "PASS all seven integrated DOT profiles through scratchpad and DMA"
for id in 1041 107f 10ef 1100 4e51 ffff; do
    if build/npu-hardware 4 "$id"; then exit 1; fi
    if NPU_PCI=$id build/npu-profile; then exit 1; fi
done
build/npu-hardware 4 10f0 | grep '"deviceID":176' | awk 'END{exit NR!=4}'
build/npu-hardware 1 10ff | grep '"deviceID":191'
echo "PASS compiled artifact specialization, identity, timing and PCI bounds"
