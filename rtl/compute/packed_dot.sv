// DOT reads M pairs of packed words and retires a little-endian 64-bit sum.
// Phase 1 captures A, 2 consumes B, 3 and 4 commit the two result words.
// No scratch or product write is possible on a stalled or invalid beat.
module packed_dot (
    input wire clk, reset, start, ready,
    input wire [31:0] a, b, dst, length, word_in,
    output wire [31:0] read_addr, write_addr, word_out,
    output wire write_en, step, done,
    output logic fault,
    output logic [2:0] phase
);
    logic [31:0] index;
    logic [31:0] lhs;
    wire active = ready && !reset && !fault;
    wire capture = active && phase == 1;
    wire consume = active && phase == 2;
    wire invalid;
    wire [63:0] sum;
    wire clear = start || reset;
    product arithmetic (.clk(clk), .clear(clear), .enable(consume), .a(lhs), .b(word_in), .invalid(invalid), .acc(sum));
    assign read_addr = (phase == 1 ? a : b) + (index << 2);
    assign write_addr = dst + (phase == 4 ? 4 : 0);
    assign word_out = phase == 4 ? sum[63:32] : sum[31:0];
    assign write_en = active && (phase == 3 || phase == 4);
    assign step = consume && !invalid;
    assign done = active && phase == 4;
    always_ff @(posedge clk) begin
        if (start) index <= 0;
        if (start) phase <= 1;
        if (capture) lhs <= word_in;
        if (capture) phase <= 2;
        if (consume && invalid) fault <= 1;
        if (step) index <= index + 1;
        if (step) phase <= index + 1 == length ? 3 : 1;
        if (active && phase == 3) phase <= 4;
        if (done || reset) phase <= 0;
        if (reset) fault <= 0;
        if (reset) index <= 0;
        if (reset) lhs <= 0;
    end
endmodule
