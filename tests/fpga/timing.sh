#!/bin/sh
set -eu
out=outputs/fpga/timing
mkdir -p "$out"
analyze() {
    PATH=/nonexistent build/onfpga-device time-series7 outputs/device/a100 \
        examples/fpga/nexys-a7/board.pins build/fpga/nexys-a7.bin "$1"
}
# Equal unit delays measure topology only. No vendor speed-grade claims.
analyze tests/fpga/unit.delay > "$out/paths"
cat "$out/paths"
awk '/^setup |^hold / {
    split($4,s,"="); split($5,d,"="); split($6,l,"="); split($7,h,"=")
    if ($3!="violations=0" || d[2]!=1+l[2]+h[2]) exit 1
    if ($1=="setup" && (l[2]<1 || h[2]<1 || s[2]!=999999-d[2])) exit 1
    if ($1=="hold" && s[2]!=d[2]-1) exit 1
    count++
} END { if(count!=2) exit 1 }' "$out/paths"
sed 's/^period .*/period 1/;s/_hold 1/_hold 1000000/' tests/fpga/unit.delay > "$out/tight.delay"
status=0
analyze "$out/tight.delay" > "$out/violations" || status=$?
test "$status" -eq 2
grep '^setup .* slack_ps=-' "$out/violations"
grep '^hold .* slack_ps=-' "$out/violations"
echo 'PASS decoded path lengths and rejection of impossible setup and hold budgets'
