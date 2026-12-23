// Normalize after cancellation and round once, nearest with ties to even.
// The leading bit of the unshifted unit magnitude is at position 120.
module fp_round (
    input wire sign, wide,
    input wire [63:0] hi, lo,
    input wire [13:0] exponent,
    output wire [63:0] result
);
    wire [6:0] top, bottom;
    clz64 high_count (.x(hi), .count(top));
    clz64 low_count (.x(lo), .count(bottom));
    wire [7:0] leading = hi != 0 ? top : bottom + 64;
    wire [5:0] n = leading[5:0];
    wire [63:0] carry_in = n == 0 ? 0 : lo >> (64 - n);
    wire [63:0] normalized = hi == 0 ? lo << n : (hi << n) | carry_in;
    wire tail = hi != 0 && (lo << n) != 0;
    wire [13:0] effective = exponent + 7 - leading;
    wire [13:0] floor_exp = wide ? 3074 : 3970;
    wire [13:0] ceil_exp = wide ? 5119 : 4223;
    wire [5:0] frac = wide ? 52 : 23;
    wire [13:0] extra = effective < floor_exp ? floor_exp - effective : 0;
    wire [13:0] drop = 63 - frac + extra;
    wire [63:0] kept = drop >= 64 ? 0 : normalized >> drop;
    wire [63:0] half_bit = drop > 64 ? 0 : 64'd1 << (drop - 1);
    wire sticky = tail || (normalized & (half_bit - 1)) != 0;
    wire increment = (normalized & half_bit) != 0 && (sticky || kept[0]);
    wire [63:0] prefix = effective > floor_exp ? effective - floor_exp : 0;
    wire [63:0] mag = (prefix << frac) + kept + increment;
    wire [63:0] sign_bit = (64'd0 + sign) << (wide ? 63 : 31);
    wire [63:0] infinity = wide ? 64'h7ff0000000000000 : 64'h7f800000;
    assign result = sign_bit | ((hi | lo) == 0 ? 0 : effective > ceil_exp ? infinity : mag);
endmodule
