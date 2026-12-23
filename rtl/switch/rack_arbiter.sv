// One independent round-robin grant per destination server port.
// A blocked transfer keeps both payload and priority at the ingress.
module rack_arbiter (
    input wire clk, reset, ready,
    input wire [7:0] requests,
    input wire [63:0] d0, d1, d2, d3, d4, d5, d6, d7,
    input wire [31:0] a0, a1, a2, a3, a4, a5, a6, a7,
    output wire [63:0] data,
    output wire [31:0] address,
    output wire [2:0] winner,
    output wire transfer
);
    logic [2:0] first;
    wire [2:0] candidate0 = first + 0;
    wire request0 = (requests >> candidate0) & 1;
    wire [2:0] candidate1 = first + 1;
    wire request1 = (requests >> candidate1) & 1;
    wire [2:0] candidate2 = first + 2;
    wire request2 = (requests >> candidate2) & 1;
    wire [2:0] candidate3 = first + 3;
    wire request3 = (requests >> candidate3) & 1;
    wire [2:0] candidate4 = first + 4;
    wire request4 = (requests >> candidate4) & 1;
    wire [2:0] candidate5 = first + 5;
    wire request5 = (requests >> candidate5) & 1;
    wire [2:0] candidate6 = first + 6;
    wire request6 = (requests >> candidate6) & 1;
    wire [2:0] candidate7 = first + 7;
    assign winner = request0 ? candidate0 : request1 ? candidate1 : request2 ? candidate2 : request3 ? candidate3 : request4 ? candidate4 : request5 ? candidate5 : request6 ? candidate6 : candidate7;
    assign data = winner == 0 ? d0 : winner == 1 ? d1 : winner == 2 ? d2 : winner == 3 ? d3 : winner == 4 ? d4 : winner == 5 ? d5 : winner == 6 ? d6 : d7;
    assign address = winner == 0 ? a0 : winner == 1 ? a1 : winner == 2 ? a2 : winner == 3 ? a3 : winner == 4 ? a4 : winner == 5 ? a5 : winner == 6 ? a6 : a7;
    assign transfer = !reset && ready && requests != 0;
    always_ff @(posedge clk) begin
        if (transfer) first <= winner + 1;
        if (reset) first <= 0;
    end
endmodule
