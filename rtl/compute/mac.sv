module mac (
    input wire [7:0] a,
    input wire [7:0] b,
    input wire [31:0] acc,
    output wire [31:0] result
);
    wire [31:0] x = (a ^ 128) - 128;
    wire [31:0] y = (b ^ 128) - 128;
    assign result = acc + x * y;
endmodule
