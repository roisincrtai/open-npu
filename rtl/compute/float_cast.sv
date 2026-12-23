// FP32 to BF16, round to nearest with ties to even. Preserve NaN sign and quiet.
module float_cast (
    input wire [31:0] fp32,
    input wire [15:0] bf16,
    output wire [15:0] narrowed,
    output wire [31:0] widened
);
    wire nan_input = fp32[30:23] == 255 && fp32[22:0] != 0;
    wire [31:0] rounded = fp32 + 32767 + fp32[16];
    assign narrowed = nan_input ? fp32[31:16] | 64 : rounded[31:16];
    assign widened = bf16 << 16;
endmodule
