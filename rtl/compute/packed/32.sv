module product (
    input wire clk,
    input wire clear,
    input wire enable,
    input wire [31:0] a,
    input wire [31:0] b,
    output wire invalid,
    output logic [63:0] acc
);
    assign invalid = 0;
    wire [63:0] a0 = (64'd0 + (a[31:0] ^ 32'd2147483648)) - 64'd2147483648;
    wire [63:0] b0 = (64'd0 + (b[31:0] ^ 32'd2147483648)) - 64'd2147483648;
    wire [63:0] dot = a0 * b0;
    always_ff @(posedge clk) begin
        if (enable && !invalid) acc <= acc + dot;
        if (clear) acc <= 0;
    end
endmodule
