// Fused A * B + C. Preserve both limbs until final rounding.
// FP16, BF16 and TF32 have FP32 accumulators. FP64 retains 53 bits.
module fp_fma (
    input wire [63:0] a, b, c,
    input wire [2:0] fmt,
    output wire [63:0] result
);
    wire wide = fmt == 5;
    wire [2:0] acc_fmt = wide ? 5 : 4;
    wire as, az, ai, an;
    wire [63:0] am;
    wire [13:0] ae;
    fp_unpack decode_a (
        .raw(a), .fmt(fmt), .sign(as), .zero(az),
        .inf(ai), .nan(an), .sig(am), .exponent(ae)
    );
    wire bs, bz, bi, bn;
    wire [63:0] bm;
    wire [13:0] be;
    fp_unpack decode_b (
        .raw(b), .fmt(fmt), .sign(bs), .zero(bz),
        .inf(bi), .nan(bn), .sig(bm), .exponent(be)
    );
    wire cs, cz, ci, cn;
    wire [63:0] cm;
    wire [13:0] ce;
    fp_unpack decode_c (
        .raw(c), .fmt(acc_fmt), .sign(cs), .zero(cz),
        .inf(ci), .nan(cn), .sig(cm), .exponent(ce)
    );
    wire [63:0] ph, pl;
    fp_multiply multiply (.a(am), .b(bm), .hi(ph), .lo(pl));
    wire ps = as ^ bs;
    wire [13:0] pe = az || bz ? 0 : ae + be - 4096;
    wire [13:0] top_exp = pe > ce ? pe : ce;
    wire [13:0] dp = top_exp - pe;
    wire [13:0] dc = top_exp - ce;
    // Reserve sixteen low bits before alignment. When the addend is
    // one binade larger, a one-bit shift must preserve the product LSB
    // through near-total cancellation. The common binary point is 120.
    wire [63:0] p_upper = (ph << 16) | (pl >> 48);
    wire [63:0] p_lower = pl << 16;
    wire [63:0] ch = cm << 4;
    wire [63:0] cl = 0;
    wire [63:0] xh, xl, yh, yl;
    fp_align product_align (.hi(p_upper), .lo(p_lower), .distance(dp), .upper(xh), .lower(xl));
    fp_align addend_align (.hi(ch), .lo(cl), .distance(dc), .upper(yh), .lower(yl));
    wire subtract = ps != cs;
    wire swap = yh > xh || (yh == xh && yl > xl);
    wire [63:0] low_sum = xl + yl;
    wire [63:0] hi = !subtract ? xh + yh + (low_sum < xl) : swap ? yh - xh - (yl < xl) : xh - yh - (xl < yl);
    wire [63:0] lo = !subtract ? low_sum : swap ? yl - xl : xl - yl;
    wire sign = subtract && hi == 0 && lo == 0 ? 0 : swap ? cs : ps;
    wire [63:0] rounded;
    fp_round rounding (.sign(sign), .wide(wide), .hi(hi), .lo(lo), .exponent(top_exp), .result(rounded));
    wire product_inf = ai || bi;
    wire invalid = an || bn || cn || (ai && bz) || (bi && az) || (product_inf && ci && subtract);
    wire [63:0] qnan = wide ? 64'h7ff8000000000000 : 64'h7fc00000;
    wire [63:0] infinity = wide ? 64'h7ff0000000000000 : 64'h7f800000;
    wire [63:0] inf_sign = (64'd0 + (product_inf ? ps : cs)) << (wide ? 63 : 31);
    assign result = fmt == 6 ? a * b + c : invalid ? qnan : product_inf || ci ? inf_sign | infinity : rounded;
endmodule
