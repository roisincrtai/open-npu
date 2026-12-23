// One lane with four sequential SRAM reads, one accumulate edge and
// two writeback edges per reduction. Inputs occupy 64-bit slots.
module wide_dot (
    input wire clk, reset, start, ready,
    input wire [31:0] a, b, dst, length, word_in,
    input wire [2:0] fmt,
    output wire [31:0] read_addr, write_addr, word_out,
    output wire write_en, step, done,
    output logic [2:0] phase
);
    logic [63:0] lhs, rhs, sum;
    logic [31:0] index;
    wire active = ready && !reset;
    wire [63:0] upper = (64'd0 + word_in) << 32;
    wire [63:0] next_sum;
    fp_fma arithmetic (.a(lhs), .b(rhs), .c(sum), .fmt(fmt), .result(next_sum));
    assign read_addr = (phase <= 2 ? a : b) + (index << 3) + (phase == 2 || phase == 4 ? 4 : 0);
    assign step = active && phase == 5;
    assign write_addr = dst + (phase == 7 ? 4 : 0);
    assign word_out = phase == 7 ? sum[63:32] : sum[31:0];
    assign write_en = active && (phase == 6 || phase == 7);
    assign done = active && phase == 7;
    always_ff @(posedge clk) begin
        if (start) phase <= 1;
        if (start) index <= 0;
        if (start) sum <= 0;
        if (active && phase == 1) lhs <= word_in;
        if (active && phase == 2) lhs <= lhs | upper;
        if (active && phase == 3) rhs <= word_in;
        if (active && phase == 4) rhs <= rhs | upper;
        if (active && phase >= 1 && phase <= 4) phase <= phase + 1;
        if (step) sum <= next_sum;
        if (step) index <= index + 1;
        if (step) phase <= index + 1 == length ? 6 : 1;
        if (active && phase == 6) phase <= 7;
        if (done || reset) phase <= 0;
        if (reset) lhs <= 0;
        if (reset) rhs <= 0;
        if (reset) sum <= 0;
    end
endmodule
