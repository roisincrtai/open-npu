module fabric_row (
    input wire clk, load, serial_in,
    input wire [7:0] previous,
    input wire [3:0] switches, feedback,
    output wire serial_out,
    output wire [7:0] result
);
    wire [15:0] tracks = previous | (switches << 8) | (feedback << 12);
    wire y0, s0;
    fabric_cell lut0 (
        .clk(clk), .load(load), .serial_in(serial_in),
        .tracks(tracks), .serial_out(s0), .result(y0)
    );
    wire y1, s1;
    fabric_cell lut1 (
        .clk(clk), .load(load), .serial_in(s0),
        .tracks(tracks), .serial_out(s1), .result(y1)
    );
    wire y2, s2;
    fabric_cell lut2 (
        .clk(clk), .load(load), .serial_in(s1),
        .tracks(tracks), .serial_out(s2), .result(y2)
    );
    wire y3, s3;
    fabric_cell lut3 (
        .clk(clk), .load(load), .serial_in(s2),
        .tracks(tracks), .serial_out(s3), .result(y3)
    );
    wire y4, s4;
    fabric_cell lut4 (
        .clk(clk), .load(load), .serial_in(s3),
        .tracks(tracks), .serial_out(s4), .result(y4)
    );
    wire y5, s5;
    fabric_cell lut5 (
        .clk(clk), .load(load), .serial_in(s4),
        .tracks(tracks), .serial_out(s5), .result(y5)
    );
    wire y6, s6;
    fabric_cell lut6 (
        .clk(clk), .load(load), .serial_in(s5),
        .tracks(tracks), .serial_out(s6), .result(y6)
    );
    wire y7, s7;
    fabric_cell lut7 (
        .clk(clk), .load(load), .serial_in(s6),
        .tracks(tracks), .serial_out(s7), .result(y7)
    );
    assign serial_out = s7;
    assign result = (y0 << 0) | (y1 << 1) | (y2 << 2) | (y3 << 3) | (y4 << 4) | (y5 << 5) | (y6 << 6) | (y7 << 7);
endmodule
