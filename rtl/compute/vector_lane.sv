module vector_lane (
    input wire clk,
    input wire capture,
    input wire [31:0] data,
    output wire [31:0] sum
);
    logic [31:0] lhs;
    assign sum = lhs + data;
    always_ff @(posedge clk) begin
        if (capture) lhs <= data;
    end
endmodule
