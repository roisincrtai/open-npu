module product (
    input wire clk,
    input wire clear,
    input wire enable,
    input wire [31:0] a,
    input wire [31:0] b,
    output wire invalid,
    output logic [63:0] acc
);
    assign invalid = a >= 243 || b >= 243;
    wire [63:0] a0 = 64'd0 + ((a / 1) % 3) - 1;
    wire [63:0] b0 = 64'd0 + ((b / 1) % 3) - 1;
    wire [63:0] a1 = 64'd0 + ((a / 3) % 3) - 1;
    wire [63:0] b1 = 64'd0 + ((b / 3) % 3) - 1;
    wire [63:0] a2 = 64'd0 + ((a / 9) % 3) - 1;
    wire [63:0] b2 = 64'd0 + ((b / 9) % 3) - 1;
    wire [63:0] a3 = 64'd0 + ((a / 27) % 3) - 1;
    wire [63:0] b3 = 64'd0 + ((b / 27) % 3) - 1;
    wire [63:0] a4 = 64'd0 + ((a / 81) % 3) - 1;
    wire [63:0] b4 = 64'd0 + ((b / 81) % 3) - 1;
    wire [63:0] dot = a0 * b0 + a1 * b1 + a2 * b2 + a3 * b3 + a4 * b4;
    always_ff @(posedge clk) begin
        if (enable && !invalid) acc <= acc + dot;
        if (clear) acc <= 0;
    end
endmodule
