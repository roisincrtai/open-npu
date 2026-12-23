// Validate the full-width fields before truncating to local SRAM addresses.
// Limit dimensions before using 64-bit products as byte lengths. The external
// image allocation is checked separately at the transport boundary.
module descriptor_guard (
    input wire [31:0] op, dst, a, b, m, n, k, shift,
    output wire invalid
);
    wire dma = op == 1 || op == 2;
    wire matrix = op == 3 || op == 4;
    wire wide = op == 9;
    wire peer = op == 7 || op == 8;
    wire [63:0] mn = (64'd0 + m) * n;
    wire [63:0] mk = (64'd0 + m) * k;
    wire [63:0] kn = (64'd0 + k) * n;
    wire [63:0] dlen = matrix ? mn << 2 : (op == 6 || wide) ? 8 : m;
    wire [63:0] alen = wide ? (64'd0 + m) << 3 : op == 3 ? mk : op == 4 ? mn << 2 : op == 5 || op == 6 ? (64'd0 + m) << 2 : m;
    wire [63:0] blen = wide ? (64'd0 + m) << 3 : op == 3 ? kn : op == 4 ? (64'd0 + n) << 2 : (64'd0 + m) << 2;
    wire [63:0] dend = dst + dlen;
    wire [63:0] aend = a + alen;
    wire [63:0] bend = b + blen;
    wire bad_d = !peer && dend > (op == 2 ? 64'h100000000 : 131072);
    wire bad_a = aend > (op == 1 ? 64'h100000000 : 131072);
    wire bad_b = (matrix || op == 6 || wide) && bend > 131072;
    wire overlap_a = dst < aend && a < dend && !(op == 4 && dst == a);
    wire overlap_b = dst < bend && b < dend;
    wire alias_error = !dma && !peer && (overlap_a || (op != 5 && overlap_b));
    wire misaligned_d = (matrix || op == 6 || wide) && dst[1:0] != 0;
    wire misaligned_a = (op == 4 || op == 5 || op == 6 || wide) && a[1:0] != 0;
    wire misaligned_b = (op == 4 || op == 6 || wide) && b[1:0] != 0;
    wire shape = m == 0 || m > 131072 || n > 131072 || k > 131072 || (matrix && n == 0) || (op == 3 && k == 0);
    wire reserved = (wide ? (n < 1 || n > 6) : (!matrix && n != 0)) || (op != 3 && k != 0) || (op != 5 && shift != 0) || shift > 31;
    wire bad_fields = ((dma || peer || op == 5) && b != 0) || (peer && (dst != 0 || m[1:0] != 0));
    assign invalid = op < 1 || op > 9 || shape || reserved || bad_fields || bad_d || bad_a || bad_b || alias_error || misaligned_d || misaligned_a || misaligned_b;
endmodule
