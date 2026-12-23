// Exact 53 x 53 product split at bit 64, with a binary point at bit 104.
module fp_multiply (
    input wire [63:0] a, b,
    output wire [63:0] hi, lo
);
    wire [63:0] x = a[31:0];
    wire [63:0] y = b[31:0];
    wire [63:0] u = a[52:32];
    wire [63:0] v = b[52:32];
    wire [63:0] base = x * y;
    wire [63:0] cross_term = x * v + y * u;
    wire [63:0] bottom = base + (cross_term << 32);
    assign lo = bottom;
    assign hi = u * v + (cross_term >> 32) + (bottom < base);
endmodule
