// Parallel-to-serial converter. Freeze lane count from launch to final beat.
module link_tx (
    input wire clk, reset, launch, ready,
    input wire [63:0] frame,
    input wire [3:0] lanes,
    output logic [3:0] width,
    output logic [6:0] remaining,
    output wire [7:0] symbols,
    output wire valid
);
    logic [63:0] shifter;
    wire supported = lanes == 1 || lanes == 2 || lanes == 4 || lanes == 8;
    wire start = launch && !reset && remaining == 0 && supported;
    assign valid = !reset && remaining != 0;
    assign symbols = valid ? shifter[7:0] & ((1 << width) - 1) : 0;
    always_ff @(posedge clk) begin
        if (start) shifter <= frame;
        if (start) width <= lanes;
        if (start) remaining <= 64;
        if (valid && ready) shifter <= shifter >> width;
        if (valid && ready) remaining <= remaining - width;
        if (reset) remaining <= 0;
        if (reset) width <= 0;
    end
endmodule
