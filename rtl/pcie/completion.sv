// Single outstanding read. Hold header, requester, tag and payload stable
// through downstream backpressure. Unsupported requests carry no data.
module pcie_completion (
    input wire clk, reset, request, supported, ready,
    input wire [15:0] completer,
    input wire [31:0] requester, address, data,
    output logic valid,
    output logic [31:0] dw0, dw1, dw2, payload
);
    always_ff @(posedge clk) begin
        if (valid && ready) valid <= 0;
        if (request) valid <= 1;
        if (request) dw0 <= supported ? 32'h4a000001 : 32'h0a000000;
        if (request) dw1 <= (completer << 16) | (supported ? 4 : 8192);
        if (request) dw2 <= (requester & 32'hffffff00) | (supported ? address[6:0] : 0);
        if (request) payload <= supported ? data : 0;
        if (reset) valid <= 0;
    end
endmodule
