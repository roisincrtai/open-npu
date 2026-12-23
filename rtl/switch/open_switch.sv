// Node ingress. Choose the first requesting chip at or after the rotating
// pointer, wrapping once. A stalled request never advances the pointer.
module open_switch (
    input wire clk, reset, grant,
    input wire [15:0] requests,
    input wire [4:0] chips,
    output wire [3:0] winner,
    output wire valid
);
    logic [3:0] first;
    wire [15:0] mask = (32'd1 << chips) - 1;
    wire [15:0] pending = requests & mask;
    wire [15:0] upper = pending & (32'hffff << first);
    wire [15:0] eligible = upper == 0 ? pending : upper;
    wire [15:0] select_one = eligible & (0 - eligible);
    wire [3:0] bit3 = (select_one & 16'hff00) != 0 ? 8 : 0;
    wire [3:0] bit2 = (select_one & 16'hf0f0) != 0 ? 4 : 0;
    wire [3:0] bit1 = (select_one & 16'hcccc) != 0 ? 2 : 0;
    wire [3:0] bit0 = (select_one & 16'haaaa) != 0 ? 1 : 0;
    assign valid = pending != 0 && chips <= 16;
    assign winner = bit3 | bit2 | bit1 | bit0;
    always_ff @(posedge clk) begin
        if (grant && valid) first <= winner + 1 == chips ? 0 : winner + 1;
        if (reset) first <= 0;
    end
endmodule
