// One round-robin output pointer, advanced only after a frame grant.
module open_switch (
    input wire clk,
    input wire reset,
    input wire grant,
    input wire [7:0] winner,
    input wire [7:0] last,
    output logic [7:0] first
);
    always_ff @(posedge clk) begin
        if (grant) first <= winner == last ? 0 : winner + 1;
        if (reset) first <= 0;
    end
endmodule
