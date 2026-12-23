// Abstract 125 GB/s channel at 1.2 GHz. Exactly 625 bursts per 768 cycles.
module bandwidth_budget (
    input wire clk,
    input wire reset,
    input wire enable,
    input wire [31:0] demand,
    output logic [31:0] served,
    output wire complete
);
    logic [9:0] credit;
    wire [10:0] next_credit = credit + 625;
    assign complete = served == demand;
    wire advance = enable && !complete;
    always_ff @(posedge clk) begin
        if (advance) credit <= next_credit >= 768 ? next_credit - 768 : next_credit;
        if (advance && next_credit >= 768) served <= served + 1;
        if (reset) credit <= 0;
        if (reset) served <= 0;
    end
endmodule
