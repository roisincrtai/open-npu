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
    wire [63:0] a0 = (64'd0 + (a[7:0] ^ 32'd128)) - 64'd128;
    wire [63:0] b0 = (64'd0 + (b[7:0] ^ 32'd128)) - 64'd128;
    wire [63:0] a1 = (64'd0 + (a[15:8] ^ 32'd128)) - 64'd128;
    wire [63:0] b1 = (64'd0 + (b[15:8] ^ 32'd128)) - 64'd128;
    wire [63:0] a2 = (64'd0 + (a[23:16] ^ 32'd128)) - 64'd128;
    wire [63:0] b2 = (64'd0 + (b[23:16] ^ 32'd128)) - 64'd128;
    wire [63:0] a3 = (64'd0 + (a[31:24] ^ 32'd128)) - 64'd128;
    wire [63:0] b3 = (64'd0 + (b[31:24] ^ 32'd128)) - 64'd128;
    wire [63:0] dot = a0 * b0 + a1 * b1 + a2 * b2 + a3 * b3;
    always_ff @(posedge clk) begin
        if (enable && !invalid) acc <= acc + dot;
        if (clear) acc <= 0;
    end
endmodule
