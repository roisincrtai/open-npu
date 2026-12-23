module requant (
    input wire [31:0] value,
    input wire [4:0] shift,
    output wire [7:0] result
);
    wire [31:0] mag = value[31] ? 0 - value : value;
    wire [31:0] q = mag >> shift;
    wire [31:0] rem = mag & ((32'd1 << shift) - 1);
    wire [31:0] half = (32'd1 << shift) >> 1;
    wire [31:0] rounded = q + ((shift != 0) && ((rem > half) || ((rem == half) && q[0])));
    assign result = value[31] ? (rounded > 128 ? 128 : 0 - rounded) : (rounded > 127 ? 127 : rounded);
endmodule
