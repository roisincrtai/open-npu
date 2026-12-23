module product (
    input wire clk,
    input wire clear,
    input wire enable,
    input wire [31:0] a,
    input wire [31:0] b,
    output wire invalid,
    output logic [63:0] acc
);
    assign invalid = 0;
    wire [63:0] a0 = (64'd0 + (a[3:0] ^ 32'd8)) - 64'd8;
    wire [63:0] b0 = (64'd0 + (b[3:0] ^ 32'd8)) - 64'd8;
    wire [63:0] a1 = (64'd0 + (a[7:4] ^ 32'd8)) - 64'd8;
    wire [63:0] b1 = (64'd0 + (b[7:4] ^ 32'd8)) - 64'd8;
    wire [63:0] a2 = (64'd0 + (a[11:8] ^ 32'd8)) - 64'd8;
    wire [63:0] b2 = (64'd0 + (b[11:8] ^ 32'd8)) - 64'd8;
    wire [63:0] a3 = (64'd0 + (a[15:12] ^ 32'd8)) - 64'd8;
    wire [63:0] b3 = (64'd0 + (b[15:12] ^ 32'd8)) - 64'd8;
    wire [63:0] a4 = (64'd0 + (a[19:16] ^ 32'd8)) - 64'd8;
    wire [63:0] b4 = (64'd0 + (b[19:16] ^ 32'd8)) - 64'd8;
    wire [63:0] a5 = (64'd0 + (a[23:20] ^ 32'd8)) - 64'd8;
    wire [63:0] b5 = (64'd0 + (b[23:20] ^ 32'd8)) - 64'd8;
    wire [63:0] a6 = (64'd0 + (a[27:24] ^ 32'd8)) - 64'd8;
    wire [63:0] b6 = (64'd0 + (b[27:24] ^ 32'd8)) - 64'd8;
    wire [63:0] a7 = (64'd0 + (a[31:28] ^ 32'd8)) - 64'd8;
    wire [63:0] b7 = (64'd0 + (b[31:28] ^ 32'd8)) - 64'd8;
    wire [63:0] dot = a0 * b0 + a1 * b1 + a2 * b2 + a3 * b3 + a4 * b4 + a5 * b5 + a6 * b6 + a7 * b7;
    always_ff @(posedge clk) begin
        if (enable && !invalid) acc <= acc + dot;
        if (clear) acc <= 0;
    end
endmodule
