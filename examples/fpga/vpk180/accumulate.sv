// SW6[1:0] and SW6[3:2] supply two unsigned operands. Each enabled edge
// adds their product to the four-bit display, modulo 16.
module accumulate (
    input wire clk,
    input wire [3:0] switches,
    output logic [3:0] leds
);
    wire [1:0] a = switches[1:0];
    wire [1:0] b = switches[3:2];
    always_ff @(posedge clk) begin
        if (1) leds <= leds + a * b;
    end
endmodule
