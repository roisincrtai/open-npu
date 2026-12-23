// 8192 x 32 synchronous bank with four independent byte write enables.
// Both accesses and output updates occur on a rising edge. SRAM contents
// are intentionally preserved across control resets.
module sram_bank (
    input wire clk, read_en,
    input wire [12:0] addr,
    input wire [3:0] mask,
    input wire [31:0] data,
    output wire [31:0] q
);
    logic [7:0] lane0 [0:8191];
    logic [7:0] lane1 [0:8191];
    logic [7:0] lane2 [0:8191];
    logic [7:0] lane3 [0:8191];
    logic [7:0] q0, q1, q2, q3;
    assign q = q0 | (q1 << 8) | (q2 << 16) | (q3 << 24);
    always_ff @(posedge clk) begin
        if (mask[0]) lane0[addr] <= data[7:0];
        if (mask[1]) lane1[addr] <= data[15:8];
        if (mask[2]) lane2[addr] <= data[23:16];
        if (mask[3]) lane3[addr] <= data[31:24];
        if (read_en) q0 <= lane0[addr];
        if (read_en) q1 <= lane1[addr];
        if (read_en) q2 <= lane2[addr];
        if (read_en) q3 <= lane3[addr];
    end
endmodule
