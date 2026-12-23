module array_row (
    input wire clk,
    input wire clear,
    input wire accept_a,
    input wire load_b,
    input wire [2:0] column,
    input wire step,
    input wire [7:0] data,
    output wire [31:0] result
);
    wire take0 = load_b && column == 0;
    wire [31:0] value0;
    tensor_lane lane0 (.clk(clk), .clear(clear), .accept_a(accept_a), .accept_b(take0), .enable(step), .data(data), .acc(value0));
    wire take1 = load_b && column == 1;
    wire [31:0] value1;
    tensor_lane lane1 (.clk(clk), .clear(clear), .accept_a(accept_a), .accept_b(take1), .enable(step), .data(data), .acc(value1));
    wire take2 = load_b && column == 2;
    wire [31:0] value2;
    tensor_lane lane2 (.clk(clk), .clear(clear), .accept_a(accept_a), .accept_b(take2), .enable(step), .data(data), .acc(value2));
    wire take3 = load_b && column == 3;
    wire [31:0] value3;
    tensor_lane lane3 (.clk(clk), .clear(clear), .accept_a(accept_a), .accept_b(take3), .enable(step), .data(data), .acc(value3));
    wire take4 = load_b && column == 4;
    wire [31:0] value4;
    tensor_lane lane4 (.clk(clk), .clear(clear), .accept_a(accept_a), .accept_b(take4), .enable(step), .data(data), .acc(value4));
    wire take5 = load_b && column == 5;
    wire [31:0] value5;
    tensor_lane lane5 (.clk(clk), .clear(clear), .accept_a(accept_a), .accept_b(take5), .enable(step), .data(data), .acc(value5));
    wire take6 = load_b && column == 6;
    wire [31:0] value6;
    tensor_lane lane6 (.clk(clk), .clear(clear), .accept_a(accept_a), .accept_b(take6), .enable(step), .data(data), .acc(value6));
    wire take7 = load_b && column == 7;
    wire [31:0] value7;
    tensor_lane lane7 (.clk(clk), .clear(clear), .accept_a(accept_a), .accept_b(take7), .enable(step), .data(data), .acc(value7));
    assign result = column == 0 ? value0 : column == 1 ? value1 : column == 2 ? value2 : column == 3 ? value3 : column == 4 ? value4 : column == 5 ? value5 : column == 6 ? value6 : value7;
endmodule
