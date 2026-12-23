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
    wire [63:0] a0 = a[0] ? 64'd1 : 64'hffffffffffffffff;
    wire [63:0] b0 = b[0] ? 64'd1 : 64'hffffffffffffffff;
    wire [63:0] a1 = a[1] ? 64'd1 : 64'hffffffffffffffff;
    wire [63:0] b1 = b[1] ? 64'd1 : 64'hffffffffffffffff;
    wire [63:0] a2 = a[2] ? 64'd1 : 64'hffffffffffffffff;
    wire [63:0] b2 = b[2] ? 64'd1 : 64'hffffffffffffffff;
    wire [63:0] a3 = a[3] ? 64'd1 : 64'hffffffffffffffff;
    wire [63:0] b3 = b[3] ? 64'd1 : 64'hffffffffffffffff;
    wire [63:0] a4 = a[4] ? 64'd1 : 64'hffffffffffffffff;
    wire [63:0] b4 = b[4] ? 64'd1 : 64'hffffffffffffffff;
    wire [63:0] a5 = a[5] ? 64'd1 : 64'hffffffffffffffff;
    wire [63:0] b5 = b[5] ? 64'd1 : 64'hffffffffffffffff;
    wire [63:0] a6 = a[6] ? 64'd1 : 64'hffffffffffffffff;
    wire [63:0] b6 = b[6] ? 64'd1 : 64'hffffffffffffffff;
    wire [63:0] a7 = a[7] ? 64'd1 : 64'hffffffffffffffff;
    wire [63:0] b7 = b[7] ? 64'd1 : 64'hffffffffffffffff;
    wire [63:0] a8 = a[8] ? 64'd1 : 64'hffffffffffffffff;
    wire [63:0] b8 = b[8] ? 64'd1 : 64'hffffffffffffffff;
    wire [63:0] a9 = a[9] ? 64'd1 : 64'hffffffffffffffff;
    wire [63:0] b9 = b[9] ? 64'd1 : 64'hffffffffffffffff;
    wire [63:0] a10 = a[10] ? 64'd1 : 64'hffffffffffffffff;
    wire [63:0] b10 = b[10] ? 64'd1 : 64'hffffffffffffffff;
    wire [63:0] a11 = a[11] ? 64'd1 : 64'hffffffffffffffff;
    wire [63:0] b11 = b[11] ? 64'd1 : 64'hffffffffffffffff;
    wire [63:0] a12 = a[12] ? 64'd1 : 64'hffffffffffffffff;
    wire [63:0] b12 = b[12] ? 64'd1 : 64'hffffffffffffffff;
    wire [63:0] a13 = a[13] ? 64'd1 : 64'hffffffffffffffff;
    wire [63:0] b13 = b[13] ? 64'd1 : 64'hffffffffffffffff;
    wire [63:0] a14 = a[14] ? 64'd1 : 64'hffffffffffffffff;
    wire [63:0] b14 = b[14] ? 64'd1 : 64'hffffffffffffffff;
    wire [63:0] a15 = a[15] ? 64'd1 : 64'hffffffffffffffff;
    wire [63:0] b15 = b[15] ? 64'd1 : 64'hffffffffffffffff;
    wire [63:0] a16 = a[16] ? 64'd1 : 64'hffffffffffffffff;
    wire [63:0] b16 = b[16] ? 64'd1 : 64'hffffffffffffffff;
    wire [63:0] a17 = a[17] ? 64'd1 : 64'hffffffffffffffff;
    wire [63:0] b17 = b[17] ? 64'd1 : 64'hffffffffffffffff;
    wire [63:0] a18 = a[18] ? 64'd1 : 64'hffffffffffffffff;
    wire [63:0] b18 = b[18] ? 64'd1 : 64'hffffffffffffffff;
    wire [63:0] a19 = a[19] ? 64'd1 : 64'hffffffffffffffff;
    wire [63:0] b19 = b[19] ? 64'd1 : 64'hffffffffffffffff;
    wire [63:0] a20 = a[20] ? 64'd1 : 64'hffffffffffffffff;
    wire [63:0] b20 = b[20] ? 64'd1 : 64'hffffffffffffffff;
    wire [63:0] a21 = a[21] ? 64'd1 : 64'hffffffffffffffff;
    wire [63:0] b21 = b[21] ? 64'd1 : 64'hffffffffffffffff;
    wire [63:0] a22 = a[22] ? 64'd1 : 64'hffffffffffffffff;
    wire [63:0] b22 = b[22] ? 64'd1 : 64'hffffffffffffffff;
    wire [63:0] a23 = a[23] ? 64'd1 : 64'hffffffffffffffff;
    wire [63:0] b23 = b[23] ? 64'd1 : 64'hffffffffffffffff;
    wire [63:0] a24 = a[24] ? 64'd1 : 64'hffffffffffffffff;
    wire [63:0] b24 = b[24] ? 64'd1 : 64'hffffffffffffffff;
    wire [63:0] a25 = a[25] ? 64'd1 : 64'hffffffffffffffff;
    wire [63:0] b25 = b[25] ? 64'd1 : 64'hffffffffffffffff;
    wire [63:0] a26 = a[26] ? 64'd1 : 64'hffffffffffffffff;
    wire [63:0] b26 = b[26] ? 64'd1 : 64'hffffffffffffffff;
    wire [63:0] a27 = a[27] ? 64'd1 : 64'hffffffffffffffff;
    wire [63:0] b27 = b[27] ? 64'd1 : 64'hffffffffffffffff;
    wire [63:0] a28 = a[28] ? 64'd1 : 64'hffffffffffffffff;
    wire [63:0] b28 = b[28] ? 64'd1 : 64'hffffffffffffffff;
    wire [63:0] a29 = a[29] ? 64'd1 : 64'hffffffffffffffff;
    wire [63:0] b29 = b[29] ? 64'd1 : 64'hffffffffffffffff;
    wire [63:0] a30 = a[30] ? 64'd1 : 64'hffffffffffffffff;
    wire [63:0] b30 = b[30] ? 64'd1 : 64'hffffffffffffffff;
    wire [63:0] a31 = a[31] ? 64'd1 : 64'hffffffffffffffff;
    wire [63:0] b31 = b[31] ? 64'd1 : 64'hffffffffffffffff;
    wire [63:0] dot = a0 * b0 + a1 * b1 + a2 * b2 + a3 * b3 + a4 * b4 + a5 * b5 + a6 * b6 + a7 * b7 + a8 * b8 + a9 * b9 + a10 * b10 + a11 * b11 + a12 * b12 + a13 * b13 + a14 * b14 + a15 * b15 + a16 * b16 + a17 * b17 + a18 * b18 + a19 * b19 + a20 * b20 + a21 * b21 + a22 * b22 + a23 * b23 + a24 * b24 + a25 * b25 + a26 * b26 + a27 * b27 + a28 * b28 + a29 * b29 + a30 * b30 + a31 * b31;
    always_ff @(posedge clk) begin
        if (enable && !invalid) acc <= acc + dot;
        if (clear) acc <= 0;
    end
endmodule
