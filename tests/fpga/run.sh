#!/bin/sh
set -eu
profiles=tools/fpga-compiler/fabrics
gpio=examples/fpga/vpk180/accumulate.sv
lane=rtl/compute/tensor_lane.sv
dir=outputs/fpga
mkdir -p build/fpga "$dir"
compile() {
    PATH=/nonexistent build/onfpga "$@"
}
reject() {
    message=$1
    shift
    if compile "$@" >"$dir/rejected.log" 2>&1; then
        echo "Unexpected success for $*" >&2
        exit 1
    fi
    grep -F "$message" "$dir/rejected.log" || { cat "$dir/rejected.log"; exit 1; }
}
compile bitstream --top accumulate --name test_gpio --fabric "$profiles/gpio8.fabric" "$gpio"
compile bitstream --top accumulate --name test_compact --fabric "$profiles/compact.fabric" "$gpio"
compile fabric --name test_compact --fabric "$profiles/compact.fabric"
compile bitstream --top tensor_lane --name test_tensor --fabric "$profiles/tensor.fabric" "$lane"
compile unpack --name test_tensor --fabric "$profiles/tensor.fabric"
PATH=/nonexistent build/npu-vlog rtl/fpga/fabric/cell.sv rtl/fpga/fabric/row.sv \
    rtl/fpga/fabric/fabric.sv examples/fpga/vpk180/gpio.sv "$gpio" \
    "$dir/test_gpio/mapped.sv" "$dir/test_compact/fabric.sv" \
    "$lane" "$dir/test_tensor/mapped.sv" "$dir/test_tensor/configured.sv" >build/fpga/check.hpp
"$CXX" -std=c++17 -O0 -UNDEBUG -Ibuild/fpga tests/fpga/check.cpp -o build/fpga/check
build/fpga/check
compile bitstream --top staging_ram --name test_ram --fabric "$profiles/staging.fabric" rtl/fpga/staging_ram.sv
compile unpack --name test_ram --fabric "$profiles/staging.fabric"
compile fabric --name test_ram --fabric "$profiles/staging.fabric"
PATH=/nonexistent build/npu-vlog rtl/fpga/staging_ram.sv "$dir/test_ram/mapped.sv" \
    "$dir/test_ram/configured.sv" "$dir/test_ram/fabric.sv" >build/fpga/memory.hpp
"$CXX" -std=c++17 -O1 -UNDEBUG -Ibuild/fpga tests/fpga/memory.cpp -o build/fpga/memory
build/fpga/memory
compile bitstream --top scratch_bram --name test_scratch --fabric "$profiles/scratch.fabric" rtl/fpga/scratch_bram.sv
test "$(grep -c '^RAM ' "$dir/test_scratch/logic.net")" = 4
compile unpack --name test_scratch --fabric "$profiles/scratch.fabric"
PATH=/nonexistent build/npu-vlog rtl/fpga/scratch_bram.sv "$dir/test_scratch/configured.sv" >build/fpga/scratch.hpp
"$CXX" -std=c++17 -O0 -UNDEBUG -Ibuild/fpga tests/fpga/scratch.cpp -o build/fpga/scratch
build/fpga/scratch
compile bitstream --top array_row --name test_hierarchy --fabric "$profiles/row.fabric" "$lane" rtl/compute/array_row.sv
compile unpack --name test_hierarchy --fabric "$profiles/row.fabric"
PATH=/nonexistent build/npu-vlog "$lane" rtl/compute/array_row.sv "$dir/test_hierarchy/configured.sv" >build/fpga/row.hpp
"$CXX" -std=c++17 -O0 -UNDEBUG -Ibuild/fpga tests/fpga/row.cpp -o build/fpga/row
build/fpga/row
test "$(grep -c '^DFF ' "$dir/test_hierarchy/logic.net")" = 384
compile bitstream --top rv32 --name test_cpu --fabric "$profiles/rv32.fabric" rtl/control/rv32.sv
compile unpack --name test_cpu --fabric "$profiles/rv32.fabric"
PATH=/nonexistent build/npu-vlog rtl/control/rv32.sv build/monitor.sv "$dir/test_cpu/configured.sv" >build/fpga/cpu.hpp
"$CXX" -std=c++17 -O0 -UNDEBUG -Ibuild/fpga tests/fpga/cpu.cpp -o build/fpga/cpu
build/fpga/cpu
compile place --top accumulate --name test_place --fabric "$profiles/gpio8.fabric" "$gpio"
compile route --top accumulate --name test_route --fabric "$profiles/gpio8.fabric" "$gpio"
cmp "$dir/test_place/sites.place" "$dir/test_gpio/sites.place"
cmp "$dir/test_route/wires.route" "$dir/test_gpio/wires.route"
for k in 3 4 5 6; do
    compile synth --top accumulate --lut "$k" --name "test_lut$k" "$gpio"
    grep -q "^LUT$k " "$dir/test_lut$k/logic.net"
done
reject 'last run did not produce' unpack --fabric "$profiles/gpio8.fabric" --name test_place
reject 'capacity' bitstream --top tensor_lane --name test_over --fabric "$profiles/compact.fabric" "$lane"
reject 'invalid output name' synth --name ../escape --top accumulate "$gpio"
reject 'wrong configuration length' unpack --fabric "$profiles/compact.fabric" --name test_gpio
reject 'unsupported RAM access' synth --top scratch rtl/memory/scratch.sv
# Only a statically disconnected asynchronous RAM can be dropped.
cat >"$dir/test_async.sv" <<'RTL'
module async_store(input wire clk, input wire [5:0] addr, input wire data, output wire q);
    logic mem [0:63];
    assign q = mem[addr];
    always_ff @(posedge clk) begin
        if (data) mem[addr] <= data;
    end
endmodule
RTL
cat >"$dir/test_live.sv" <<'RTL'
module live_store(input wire clk, input wire [5:0] addr, input wire data, output wire q);
    wire value;
    async_store store(.clk(clk), .addr(addr), .data(data), .q(value));
    assign q = data & value;
endmodule
RTL
reject 'unsupported RAM access' synth --top live_store "$dir/test_async.sv" "$dir/test_live.sv"
reject 'incompatible RAM' place --top staging_ram --name test_ram_bad --fabric "$profiles/scratch.fabric" rtl/fpga/staging_ram.sv
cp build/fpga/test_ram.onbits build/fpga/test_corrupt.onbits
printf '\001' | dd of=build/fpga/test_corrupt.onbits bs=1 seek=77 conv=notrunc 2>/dev/null
reject 'nonzero configuration padding' unpack --fabric "$profiles/staging.fabric" --name test_corrupt
printf '\377\360' | dd of=build/fpga/test_corrupt.onbits bs=1 seek=76 conv=notrunc 2>/dev/null
reject 'invalid routing selector' unpack --fabric "$profiles/staging.fabric" --name test_corrupt
echo 'ONFAB1 1 4 4 4 4 3' >"$dir/test_short.fabric"
reject 'logic depth' place --top accumulate --name test_depth --fabric "$dir/test_short.fabric" "$gpio"
echo 'module bad(input wire clk, output wire y); assign y = y; endmodule' >"$dir/test_bad.sv"
reject 'combinational loop' synth --top bad "$dir/test_bad.sv"
echo 'module bad(input wire x, output wire y); assign y = x; assign y = 0; endmodule' >"$dir/test_bad.sv"
reject 'multiple drivers' synth --top bad "$dir/test_bad.sv"
echo 'module bad(input wire clk, output wire y); assign y = clk; endmodule' >"$dir/test_bad.sv"
reject 'clock as data' synth --top bad "$dir/test_bad.sv"
echo 'module bad(input wire x, output wire y); assign y = x / 0; endmodule' >"$dir/test_bad.sv"
reject 'division by zero' synth --top bad "$dir/test_bad.sv"
echo 'ONFAB1 0 0 0 0 0 0' >"$dir/test_zero.fabric"
reject 'invalid fabric geometry' fabric --name test_zero --fabric "$dir/test_zero.fabric"
echo 'PASS hierarchy, deterministic stages, LUT3 through LUT6 and rejected designs'
