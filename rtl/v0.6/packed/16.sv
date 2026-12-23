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
    wire [63:0] a0 = (64'd0 + (a[15:0] ^ 32'd32768)) - 64'd32768;
    wire [63:0] b0 = (64'd0 + (b[15:0] ^ 32'd32768)) - 64'd32768;
    wire [63:0] a1 = (64'd0 + (a[31:16] ^ 32'd32768)) - 64'd32768;
    wire [63:0] b1 = (64'd0 + (b[31:16] ^ 32'd32768)) - 64'd32768;
    wire [63:0] dot = a0 * b0 + a1 * b1;
    always_ff @(posedge clk) begin
        if (enable && !invalid) acc <= acc + dot;
        if (clear) acc <= 0;
    end
endmodule
