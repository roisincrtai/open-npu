// Right shift a 128-bit magnitude. Jam all discarded bits into bit zero.
module fp_align (
    input wire [63:0] hi, lo,
    input wire [13:0] distance,
    output wire [63:0] upper, lower
);
    wire [5:0] n = distance[5:0];
    wire [63:0] mask = (64'd1 << n) - 1;
    wire [63:0] rotated = n == 0 ? 0 : hi << (64 - n);
    wire [63:0] low = distance >= 128 ? 0 : distance >= 64 ? hi >> n : (lo >> n) | rotated;
    wire sticky = distance >= 128 ? (hi | lo) != 0 : distance >= 64 ? lo != 0 || (hi & mask) != 0 : (lo & mask) != 0;
    assign upper = distance >= 64 ? 0 : hi >> n;
    assign lower = low | sticky;
endmodule
