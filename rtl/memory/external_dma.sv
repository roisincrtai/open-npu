// Translate a 32-bit image window into 38-bit byte addresses. One aligned
// 64-bit request at a time, with an explicit response even for writes.
// Reads reuse a beat until the next boundary. Writes collect exact strobes.
module external_dma (
    input wire clk, reset, pending, writing, advance,
    input wire [31:0] offset, length,
    input wire [37:0] window_base, capacity,
    input wire [7:0] byte_in,
    output wire [7:0] byte_out,
    output wire permit, idle,
    output logic fault,
    output wire req_valid,
    input wire req_ready,
    output logic req_write,
    output wire [37:0] req_addr,
    output logic [63:0] req_data,
    output logic [7:0] req_mask,
    input wire rsp_valid, rsp_error,
    input wire [63:0] rsp_data,
    output wire rsp_ready
);
    // 0 idle, 1 request, 2 response, 3 byte stream.
    logic [1:0] phase;
    logic [37:0] cursor;
    logic [31:0] left;
    logic [63:0] buffer_data;
    wire [63:0] start = window_base + offset;
    wire bounds = length != 0 && start + length <= capacity && capacity[2:0] == 0;
    wire begin_burst = pending && phase == 0 && !fault && !reset;
    wire [2:0] lane = cursor[2:0];
    wire [5:0] shift = lane * 8;
    wire take = advance && phase == 3 && !fault;
    wire end_beat = lane == 7 || left == 1;
    assign permit = !reset && !fault && (phase == 3 || (!pending && phase == 0));
    assign byte_out = buffer_data >> shift;
    assign idle = phase == 0;
    assign req_addr = cursor & 38'h3ffffffff8;
    assign req_valid = !reset && phase == 1;
    assign rsp_ready = !reset && phase == 2;
    wire response = rsp_valid && rsp_ready;
    wire next_beat = response && !rsp_error && req_write && left != 0;
    always_ff @(posedge clk) begin
        if (begin_burst && !bounds) fault <= 1;
        if (begin_burst && bounds) phase <= writing ? 3 : 1;
        if (begin_burst) req_write <= writing;
        if (begin_burst) left <= length;
        if (begin_burst) cursor <= start;
        if (begin_burst || next_beat) req_mask <= 0;
        if (begin_burst || next_beat) req_data <= 0;
        if (req_valid && req_ready) phase <= 2;
        if (response && rsp_error) fault <= 1;
        if (response) phase <= rsp_error || left == 0 ? 0 : 3;
        if (response && !req_write) buffer_data <= rsp_data;
        if (next_beat) cursor <= cursor + 1;
        if (take) left <= left - 1;
        if (take && !(req_write && end_beat)) cursor <= cursor + 1;
        if (take && req_write) req_data <= req_data | ((64'd0 + byte_in) << shift);
        if (take && req_write) req_mask <= req_mask | (1 << lane);
        if (take && end_beat) phase <= !req_write && left == 1 ? 0 : 1;
        if (reset) phase <= 0;
        if (reset) fault <= 0;
        if (reset) req_mask <= 0;
        if (reset) req_data <= 0;
    end
endmodule
