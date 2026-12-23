module tensor_lane (
    input wire clk,
    input wire clear,
    input wire accept_a,
    input wire accept_b,
    input wire enable,
    input wire [7:0] data,
    output logic [31:0] acc
);
    logic [7:0] a;
    logic [7:0] b;
    wire [31:0] x = (a ^ 128) - 128;
    wire [31:0] y = (b ^ 128) - 128;
    always_ff @(posedge clk) begin
        if (accept_a) a <= data;
        if (accept_b) b <= data;
        if (enable) acc <= acc + x * y;
        if (clear) acc <= 0;
    end
endmodule
