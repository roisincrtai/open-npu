// Input formats 1 FP16, 2 BF16, 3 TF32 in FP32, 4 FP32, 5 FP64.
// Nonzero significands are normalized to bit 52. Exponent bias is 4096.
module fp_unpack (
    input wire [63:0] raw,
    input wire [2:0] fmt,
    output wire sign, zero, inf, nan,
    output wire [63:0] sig,
    output wire [13:0] exponent
);
    wire half_fmt = fmt == 1;
    wire bf = fmt == 2;
    wire wide = fmt == 5;
    wire [31:0] rounded = raw[31:0] + 4095 + raw[13];
    wire [31:0] narrow = fmt == 3 && raw[30:23] != 255 ? rounded & 32'hffffe000 : raw[31:0];
    wire [10:0] field = wide ? raw[62:52] : half_fmt ? raw[14:10] : bf ? raw[14:7] : narrow[30:23];
    wire [10:0] bias = wide ? 1023 : half_fmt ? 15 : 127;
    wire special = field == 2 * bias + 1;
    wire [63:0] fraction = wide ? raw[51:0] : half_fmt ? (64'd0 + raw[9:0]) << 42 : bf ? (64'd0 + raw[6:0]) << 45 : (64'd0 + narrow[22:0]) << 29;
    wire [63:0] value = fraction | (field == 0 ? 0 : 64'h10000000000000);
    wire [6:0] lz;
    clz64 leading (.x(value), .count(lz));
    assign zero = value == 0;
    assign nan = special && fraction != 0;
    assign inf = special && fraction == 0;
    assign sign = wide ? raw[63] : (half_fmt || bf) ? raw[15] : narrow[31];
    assign sig = value << (lz - 11);
    assign exponent = zero ? 0 : 4096 + (field == 0 ? 1 : field) - bias - (lz - 11);
endmodule
