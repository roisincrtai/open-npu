// Each pin independently selects a track. The first LUT input is the
// least significant address bit. Configuration shifts in MSB first.
module fabric_cell (
    input wire clk, load, serial_in,
    input wire [15:0] tracks,
    output wire serial_out, result
);
    logic [63:0] truth;
    logic [23:0] selectors;
    assign serial_out = truth[63];
    wire p0 = tracks >> selectors[3:0];
    wire p1 = tracks >> selectors[7:4];
    wire p2 = tracks >> selectors[11:8];
    wire p3 = tracks >> selectors[15:12];
    wire p4 = tracks >> selectors[19:16];
    wire p5 = tracks >> selectors[23:20];
    wire [5:0] addr = (p0 << 0) | (p1 << 1) | (p2 << 2) | (p3 << 3) | (p4 << 4) | (p5 << 5);
    assign result = truth >> addr;
    always_ff @(posedge clk) begin
        if (load) truth <= (truth << 1) | selectors[23];
        if (load) selectors <= (selectors << 1) | serial_in;
    end
endmodule
