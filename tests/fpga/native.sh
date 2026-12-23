#!/bin/sh
set -eu
family=$1 db=$2 pins=$3 netlist=$4 run=$5
dir=outputs/fpga/$run
image=build/fpga/$run.bin
mkdir -p build/fpga/test
bad=build/fpga/test/$run.bad.bin
device() { PATH=/nonexistent build/onfpga-device "$@"; }
reject() {
    expected=$1
    shift
    if device "$@" >"$dir/rejected.log" 2>&1; then
        echo "Unexpected success for $*" >&2
        exit 1
    fi
    grep -F "$expected" "$dir/rejected.log" || { cat "$dir/rejected.log"; exit 1; }
}
test "$(cat "$dir/device.status")" = image-checked
device "verify-$family" "$db" "$image"
device "decode-$family" "$db" "$pins" "$image" > "$dir/cold.net"
cmp "$dir/cold.net" "$dir/configured.net"
if grep -q '^reset_n\[0\] ' "$pins"; then
    awk '$1=="clk" {$1="reset_n[0]"; print; next} $1=="reset_n[0]" {$1="clk"} {print}' "$pins" >"$dir/swapped.pins"
    reject 'wrong clock input' "decode-$family" "$db" "$dir/swapped.pins" "$image"
fi
# Always flip one bit, even when the frame already contains nonzero data.
flip() {
    cp "$image" "$bad"
    byte=$(od -An -tu1 -j "$1" -N 1 "$bad")
    printf "\\$(printf '%03o' "$((byte ^ 1))")" | dd of="$bad" bs=1 seek="$1" conv=notrunc 2>/dev/null
}
flip 4096
reject 'ECC' "verify-$family" "$db" "$bad"
# The last CRC data word precedes two idles, DESYNC and 32 more idles.
size=$(wc -c <"$image")
flip "$((size-148))"
reject 'CRC' "verify-$family" "$db" "$bad"
dd if="$image" of="$bad" bs=4096 count=1 2>/dev/null
reject 'truncated' "verify-$family" "$db" "$bad"
cat "$pins" "$pins" >"$dir/duplicate.pins"
reject 'duplicate pin' "$family" "$db" "$dir/duplicate.pins" "$netlist" "$run-invalid"
test "$(cat "$dir-invalid/device.status")" = incomplete
printf 'ONNET 1\nOUTPUT 2 tx\n' >"$dir/bad.net"
reject 'undriven net' "$family" "$db" "$pins" "$dir/bad.net" "$run-invalid"
echo 'PASS frame corruption, packet CRC, truncation, duplicate pad and missing driver rejected'
