// One direction. Receiver and transmitter share a modeled clock and ready.
module open_link (
    input wire clk,
    input wire reset,
    input wire launch,
    input wire [63:0] frame,
    input wire [3:0] lanes,
    input wire ready,
    output logic [63:0] received,
    output logic [6:0] remaining,
    output wire done
);
    logic [63:0] tx;
    wire active = remaining != 0 && ready;
    wire [63:0] symbols = tx & ((64'd1 << lanes) - 1);
    assign done = active && remaining == lanes;
    always_ff @(posedge clk) begin
        if (launch && remaining == 0) tx <= frame;
        if (launch && remaining == 0) remaining <= 64;
        if (active) tx <= tx >> lanes;
        if (active) received <= (received >> lanes) | (symbols << (64 - lanes));
        if (active) remaining <= remaining - lanes;
        if (reset) remaining <= 0;
    end
endmodule
