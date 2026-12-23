module product (
    input wire clk,
    input wire clear,
    input wire enable,
    input wire [31:0] a,
    input wire [31:0] b,
    output wire invalid,
    output logic [63:0] acc
);
    assign invalid = a[31:30] != 0 || b[31:30] != 0;
    wire [63:0] a0 = (64'd0 + (a[2:0] ^ 3'd4)) - 64'd4;
    wire [63:0] b0 = (64'd0 + (b[2:0] ^ 3'd4)) - 64'd4;
    wire [63:0] a1 = (64'd0 + (a[5:3] ^ 3'd4)) - 64'd4;
    wire [63:0] b1 = (64'd0 + (b[5:3] ^ 3'd4)) - 64'd4;
    wire [63:0] a2 = (64'd0 + (a[8:6] ^ 3'd4)) - 64'd4;
    wire [63:0] b2 = (64'd0 + (b[8:6] ^ 3'd4)) - 64'd4;
    wire [63:0] a3 = (64'd0 + (a[11:9] ^ 3'd4)) - 64'd4;
    wire [63:0] b3 = (64'd0 + (b[11:9] ^ 3'd4)) - 64'd4;
    wire [63:0] a4 = (64'd0 + (a[14:12] ^ 3'd4)) - 64'd4;
    wire [63:0] b4 = (64'd0 + (b[14:12] ^ 3'd4)) - 64'd4;
    wire [63:0] a5 = (64'd0 + (a[17:15] ^ 3'd4)) - 64'd4;
    wire [63:0] b5 = (64'd0 + (b[17:15] ^ 3'd4)) - 64'd4;
    wire [63:0] a6 = (64'd0 + (a[20:18] ^ 3'd4)) - 64'd4;
    wire [63:0] b6 = (64'd0 + (b[20:18] ^ 3'd4)) - 64'd4;
    wire [63:0] a7 = (64'd0 + (a[23:21] ^ 3'd4)) - 64'd4;
    wire [63:0] b7 = (64'd0 + (b[23:21] ^ 3'd4)) - 64'd4;
    wire [63:0] a8 = (64'd0 + (a[26:24] ^ 3'd4)) - 64'd4;
    wire [63:0] b8 = (64'd0 + (b[26:24] ^ 3'd4)) - 64'd4;
    wire [63:0] a9 = (64'd0 + (a[29:27] ^ 3'd4)) - 64'd4;
    wire [63:0] b9 = (64'd0 + (b[29:27] ^ 3'd4)) - 64'd4;
    wire [63:0] dot = a0 * b0 + a1 * b1 + a2 * b2 + a3 * b3 + a4 * b4 + a5 * b5 + a6 * b6 + a7 * b7 + a8 * b8 + a9 * b9;
    always_ff @(posedge clk) begin
        if (enable && !invalid) acc <= acc + dot;
        if (clear) acc <= 0;
    end
endmodule
