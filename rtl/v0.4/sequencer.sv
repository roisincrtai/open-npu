// The descriptor must remain stable through done. All ranges checked by host.
module sequencer (
    input wire clk,
    input wire reset,
    input wire launch,
    input wire ready,
    input wire [31:0] op,
    input wire [31:0] dst,
    input wire [31:0] a,
    input wire [31:0] b,
    input wire [31:0] m,
    input wire [31:0] n,
    input wire [31:0] k,
    output logic [3:0] state,
    output wire done,
    output wire [31:0] host_addr,
    output wire [31:0] read_addr,
    output wire [31:0] write_addr,
    output wire store_host,
    output wire write_byte,
    output wire write_word,
    output wire clear,
    output wire load_a,
    output wire load_b,
    output wire padded,
    output wire mac_step,
    output wire capture,
    output wire [5:0] lane
);
    // 0 idle, 1 DMA, 2 clear, 3 gather, 4 MAC, 5 drain, 6 lhs, 7 add, 8 convert
    logic [31:0] i;
    logic [31:0] j;
    logic [31:0] t;
    logic [5:0] slot;
    wire active = ready && !reset;
    wire [31:0] row = i + slot[5:3];
    wire [31:0] col = j + slot[2:0];
    wire last_tile = i + 8 >= m && j + 8 >= n;
    wire last_add = i + 1 == m && j + 1 == n;
    assign lane = slot;
    assign clear = active && state == 2;
    assign load_a = active && state == 3 && slot < 8;
    assign load_b = active && state == 3 && slot >= 8;
    assign padded = slot < 8 ? i + slot >= m : col >= n;
    assign mac_step = active && state == 4;
    assign capture = active && state == 6;
    assign store_host = active && state == 1 && op == 2;
    assign write_byte = active && ((state == 1 && op == 1) || state == 8);
    assign write_word = active && ((state == 5 && row < m && col < n) || state == 7);
    assign host_addr = (op == 1 ? a : dst) + i;
    wire [31:0] gather = slot < 8 ? a + (i + slot) * k + t : b + t * n + col;
    assign read_addr = state == 1 ? a + i : state == 3 ? gather : state == 6 ? a + 4 * (i * n + j) : state == 7 ? b + 4 * j : a + 4 * i;
    assign write_addr = state == 5 ? dst + 4 * (row * n + col) : state == 7 ? dst + 4 * (i * n + j) : dst + i;
    assign done = active && (((state == 1 || state == 8) && i + 1 == m) || (state == 5 && slot == 63 && last_tile) || (state == 7 && last_add));
    always_ff @(posedge clk) begin
        if (launch) state <= op <= 2 ? 1 : op == 3 ? 2 : op == 4 ? 6 : 8;
        if (launch) i <= 0;
        if (launch) j <= 0;
        if (active && (state == 1 || state == 8)) i <= i + 1;
        if (clear) t <= 0;
        if (clear) slot <= 0;
        if (clear) state <= 3;
        if (active && state == 3) slot <= slot + 1;
        if (active && state == 3 && slot == 15) state <= 4;
        if (mac_step) t <= t + 1;
        if (mac_step) slot <= 0;
        if (mac_step) state <= t + 1 == k ? 5 : 3;
        if (active && state == 5) slot <= slot + 1;
        if (active && state == 5 && slot == 63) state <= 2;
        if (active && state == 5 && slot == 63) j <= j + 8 >= n ? 0 : j + 8;
        if (active && state == 5 && slot == 63 && j + 8 >= n) i <= i + 8;
        if (capture) state <= 7;
        if (active && state == 7) state <= 6;
        if (active && state == 7) j <= j + 1 == n ? 0 : j + 1;
        if (active && state == 7 && j + 1 == n) i <= i + 1;
        if (reset || done) state <= 0;
    end
endmodule
