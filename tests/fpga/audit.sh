#!/bin/sh
# Diagnostic only. Run after make fpga-retarget-test. Uses separate audit
# paths, never programs hardware, and returns nonzero for unresolved gaps.
set -eu
out=outputs/fpga/audit
db=outputs/device/a100
mkdir -p "$out" build/fpga/test
gaps=0
gap() {
    echo "GAP $*"
    gaps=$((gaps + 1))
}
compile() { PATH=/nonexistent build/onfpga synth "$@"; }
device() { PATH=/nonexistent build/onfpga-device "$@"; }
probe() {
    top=$1 name=$2 profile=$3 bits=$4
    # rtl/files.f is a child-first whitespace-separated source list.
    if compile --top "$top" --name "$name" build/monitor.sv "$profile" \
            "rtl/compute/packed/$bits.sv" $(cat rtl/files.f) >"$out/$name.log" 2>&1; then
        echo "$name $(cat "$out/$name.log")"
    else
        gap "$name $(cat "$out/$name.log")"
    fi
}

for top in opennpu_board opennpu opennpu_axi opennpu_pcie opennpu_device rack_switch; do
    probe "$top" "audit_$top" build/profile.sv 8
done
for width in 1 1.58 3 4 16 32; do
    env -i NPU_PRECISION="$width" build/npu-profile >"$out/p$width.sv"
    probe opennpu_board "audit_pack_$(echo "$width" | tr . _)" "$out/p$width.sv" "$width"
done

# Hold the issue gate fully open. Change the proposed product geometry.
env -i NPU_CORES=4 NPU_THREADS=8 NPU_HBM_GB=160 NPU_CHIPS=4 \
    NPU_MHZ=250 NPU_PCI=10f1 build/npu-profile >"$out/quad.sv"
probe opennpu_board audit_quad "$out/quad.sv" 8
for run in audit_opennpu_board audit_quad; do
    grep -qx 'synth opennpu_board' "outputs/fpga/$run/run.status"
done
if cmp -s build/profile.sv "$out/quad.sv"; then
    echo "Inconclusive profile test, expected the default profile" >&2
    exit 2
fi
if cmp -s outputs/fpga/audit_opennpu_board/logic.net outputs/fpga/audit_quad/logic.net; then
    gap "Different product profiles yielded identical serial logic"
fi

quad=outputs/fpga/audit_quad/logic.net
for n in 0 1 2 3; do
    grep -q "^DFF .* engine_$n[.]die[.]compute[.]soc[.]" "$quad" || gap "missing core $n"
done
test "$(grep -c '^RAM 16 8 ' "$quad")" -eq 32 || gap "expected 4 x 8 private 64 KiB banks"

# Check whether a failed rebuild under the same name can reach the mapper.
cat >"$out/led.sv" <<'RTL'
module led(input wire clk, input wire rx, output logic tx);
    always_ff @(posedge clk) begin
        if (1) tx <= rx;
    end
endmodule
RTL
grep -E '^(clk|rx|tx)' examples/fpga/nexys-a7/board.pins >"$out/led.pins"
compile --top led --name audit_stale "$out/led.sv"
if compile --top missing --name audit_stale "$out/led.sv"; then
    echo "Missing top unexpectedly accepted" >&2
    exit 2
fi
grep -qx incomplete outputs/fpga/audit_stale/run.status
if device series7 "$db" "$out/led.pins" outputs/fpga/audit_stale/logic.net audit_stale_route 2>"$out/stale.log"; then
    gap "Mapper accepted a previous netlist from an incomplete synthesis"
else
    grep -F "incomplete synthesis" "$out/stale.log"
fi
grep -qx INCOMPLETE outputs/fpga/audit_stale/logic.net || gap "failed rebuild retained a stale netlist"

for run in nexys-video nexys-a7; do
    test -s "outputs/fpga/$run/configured.net"
    test -s "build/fpga/$run.bin"
done
if cmp -s outputs/fpga/nexys-video/configured.net outputs/fpga/nexys-a7/configured.net; then
    gap "Both targets still use the same physical cell identities"
fi
for pair in nexys-video/a7 nexys-a7/a100; do
    run=${pair%/*}
    device decode-series7 "outputs/device/${pair#*/}" "examples/fpga/$run/board.pins" "build/fpga/$run.bin" > "$out/$run.decoded"
    cmp "$out/$run.decoded" "outputs/fpga/$run/configured.net"
    build/fpga/native-check "$out/$run.decoded"
done

# Test the scope of the standalone packet checker before its first CRC reset.
# Replace the generated WBSTAR header and value with two NOOP words in a copy.
image=build/fpga/nexys-a7.bin
copy=build/fpga/test/audit-no-init.bin
device verify-series7 "$db" "$image"
test "$(od -An -tx1 -j56 -N8 "$image" | tr -d '[:space:]')" = 3002000100000000
cp "$image" "$copy"
printf '\040\000\000\000\040\000\000\000' | dd of="$copy" bs=1 seek=56 conv=notrunc 2>/dev/null
if device verify-series7 "$db" "$copy"; then
    gap "Standalone integrity check permits a changed pre-CRC initialization sequence"
fi
echo "$gaps unresolved audit findings"
test "$gaps" -eq 0
