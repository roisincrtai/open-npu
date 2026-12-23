// Serial-to-parallel converter. Count accepted bits on the receiver.
module link_rx (
    input wire clk, reset, valid, ready,
    input wire [3:0] width,
    input wire [7:0] symbols,
    output logic [63:0] received,
    output wire done
);
    logic [63:0] partial;
    logic [6:0] filled;
    wire take = valid && ready && !reset;
    wire [63:0] bits = symbols & ((64'd1 << width) - 1);
    wire [63:0] assembled = (partial >> width) | (width == 0 ? 0 : bits << (64 - width));
    assign done = take && filled + width == 64;
    always_ff @(posedge clk) begin
        if (take) partial <= assembled;
        if (take) filled <= filled + width;
        if (done) received <= assembled;
        if (reset || done) filled <= 0;
        if (reset) received <= 0;
        if (reset) partial <= 0;
    end
endmodule
