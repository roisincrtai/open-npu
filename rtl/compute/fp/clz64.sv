// Binary leading-zero tree. A zero input returns 64.
module clz64 (
    input wire [63:0] x,
    output wire [6:0] count
);
    wire s32 = x[63:32] == 0;
    wire [31:0] w32 = s32 ? x[31:0] : x[63:32];
    wire s16 = w32[31:16] == 0;
    wire [15:0] w16 = s16 ? w32[15:0] : w32[31:16];
    wire s8 = w16[15:8] == 0;
    wire [7:0] w8 = s8 ? w16[7:0] : w16[15:8];
    wire s4 = w8[7:4] == 0;
    wire [3:0] w4 = s4 ? w8[3:0] : w8[7:4];
    wire s2 = w4[3:2] == 0;
    wire [1:0] w2 = s2 ? w4[1:0] : w4[3:2];
    assign count = x == 0 ? 64 : s32 * 32 + s16 * 16 + s8 * 8 + s4 * 4 + s2 * 2 + !w2[1];
endmodule
