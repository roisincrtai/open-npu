#!/bin/sh
# Re-open the on-disk binaries in fresh processes without running the mapper.
# The decoded circuit must agree with the one exercised by the gate tests.
set -eu
check() {
    run=$1 db=$2 pins=$3
    dir=outputs/fpga/$run
    test "$(cat "$dir/device.status")" = image-checked
    PATH=/nonexistent build/onfpga-device decode-series7 "outputs/device/$db" \
        "examples/fpga/$pins.pins" "build/fpga/$run.bin" > "$dir/cold.net"
    cmp "$dir/cold.net" "$dir/configured.net"
    echo "PASS cold decode $run"
}
check nexys-a7 a100 nexys-a7/board
check nexys-video a7 nexys-video/board
for item in compute_1 compute_1_58 compute_3 compute_4 compute_8 opennpu opennpu_pcie opennpu_axi rack_switch compute_16 compute_32 opennpu_device; do
    check "routed_$item" a7 nexys-video/scan
done
check routed_dual a7 nexys-video/board
