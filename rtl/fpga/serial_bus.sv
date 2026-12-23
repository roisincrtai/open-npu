// Shared 8N1 console. A core selection remains legal during another job.
// A busy core retains its current context until the command list retires.
module serial_bus (
    input wire clk, reset, rx,
    input wire [7:0] status, read_data,
    output wire tx, run, write_en, change_context,
    output wire [15:0] addr,
    output wire [3:0] new_context,
    output logic [4:0] core_id,
    output logic [7:0] data
);
    wire [31:0] zero = 0;
    wire permitted;
    wire [31:0] cores, contexts, bits, gb, pci, chips, mhz, cap, active;
    chip_profile config_rom (.tick(zero), .ready(permitted), .cores(cores), .contexts(contexts),
        .packed_bits(bits), .hbm_gb(gb), .pci(pci), .chips(chips), .mhz(mhz), .cap(cap), .active(active));
    logic sync1;
    logic sync2;
    logic [8:0] timer;
    logic [3:0] bitno;
    logic [1:0] phase;
    logic writing;
    logic [15:0] address;
    logic returning;
    logic [9:0] txword;
    logic [8:0] divider;
    logic [3:0] left;
    wire start = bitno == 0 && !sync2;
    wire sample = bitno != 0 && timer == 0;
    wire complete = sample && bitno == 10;
    wire valid = complete && sync2 && left == 0;
    wire command = valid && phase == 0;
    wire store = valid && phase == 3;
    wire fetch = valid && phase == 2 && !writing;
    wire [15:0] location = (address & 65280) | data;
    wire locked = status == 1;
    assign run = command && data == 71 && !locked;
    assign write_en = store && !locked && !reset;
    assign addr = store ? address : location;
    wire query = command && data == 83;
    wire select_core = command && data[7:5] == 4;
    wire select_context = command && data[7:4] == 10;
    wire identify = command && data[7:4] == 12;
    wire valid_core = data[4:0] < cores;
    assign new_context = data[3:0];
    assign change_context = select_context && !locked && new_context < contexts;
    wire [7:0] info = data == 192 ? cores : data == 193 ? contexts : data == 194 ? bits : data == 195 ? gb : data == 196 ? pci : data == 197 ? pci >> 8 : data == 198 ? chips : data == 199 ? mhz : data == 200 ? mhz >> 8 : data == 201 ? cap : data == 202 ? cap >> 8 : data == 203 ? cap >> 16 : data == 204 ? active : data == 205 ? active >> 8 : data == 206 ? active >> 16 : core_id;
    wire respond = store || returning || (fetch && locked) || query || (command && data == 71) || select_core || select_context || identify;
    wire [7:0] reply = identify ? info : select_core ? (valid_core ? 6 : 21) : select_context ? (change_context ? 6 : 21) : query ? status : locked ? 21 : store || run ? 6 : read_data;
    assign tx = left == 0 ? 1 : txword[0];
    always_ff @(posedge clk) begin
        if (select_core && valid_core) core_id <= data[4:0];
        if (reset) core_id <= 0;
        if (!reset) sync1 <= rx;
        if (!reset) sync2 <= sync1;
        if (start) bitno <= 1;
        if (start) timer <= 108;
        if (bitno != 0 && timer != 0) timer <= timer - 1;
        if (sample) timer <= 216;
        if (sample) bitno <= bitno == 10 || (bitno == 1 && sync2) ? 0 : bitno + 1;
        if (sample && bitno >= 2 && bitno < 10) data <= (data >> 1) | (sync2 << 7);
        if (command) writing <= data == 87;
        if (command) phase <= data == 87 || data == 82 ? 1 : 0;
        if (valid && phase == 1) address <= data << 8;
        if (valid && phase == 1) phase <= 2;
        if (valid && phase == 2) address <= location;
        if (valid && phase == 2) phase <= writing ? 3 : 0;
        if (!reset) returning <= fetch && !locked;
        if (reset) returning <= 0;
        if (store || (complete && !sync2)) phase <= 0;
        if (respond) txword <= 512 | (reply << 1);
        if (respond) left <= 10;
        if (respond) divider <= 216;
        if (left != 0 && divider != 0) divider <= divider - 1;
        if (left != 0 && divider == 0) divider <= 216;
        if (left != 0 && divider == 0) left <= left - 1;
        if (left != 0 && divider == 0) txword <= txword >> 1;
        if (reset) sync1 <= 1;
        if (reset) sync2 <= 1;
        if (reset) bitno <= 0;
        if (reset) phase <= 0;
        if (reset) left <= 0;
    end
endmodule
