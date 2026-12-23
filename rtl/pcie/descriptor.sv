// Staging register file. A doorbell consumes exactly eight freshly
// written words. The chip captures all eight on the doorbell edge.
module pcie_descriptor (
    input wire clk, reset, stage, ring, available,
    input wire [2:0] field,
    input wire [31:0] data,
    output wire submit, last, error,
    output logic [31:0] op, dst, a, b, m, n, k, shift
);
    logic [7:0] written;
    assign submit = ring && available && written == 255 && data <= 1;
    assign last = data[0];
    assign error = (ring && !submit) || (stage && !available);
    wire capture = stage && available;
    always_ff @(posedge clk) begin
        if (capture) written <= written | (1 << field);
        if (capture && field == 0) op <= data;
        if (capture && field == 1) dst <= data;
        if (capture && field == 2) a <= data;
        if (capture && field == 3) b <= data;
        if (capture && field == 4) m <= data;
        if (capture && field == 5) n <= data;
        if (capture && field == 6) k <= data;
        if (capture && field == 7) shift <= data;
        if (submit || reset) written <= 0;
    end
endmodule
