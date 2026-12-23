// One descriptor column. Pushes and retirements are mutually exclusive.
// Bypass row zero on its initial write so that a one-entry queue never
// depends on the device-specific read-during-write behavior of block RAM.
module command_bank (
    input wire clk, append, advance,
    input wire [7:0] write_addr, next_row,
    input wire [31:0] field,
    output logic [31:0] current
);
    logic [31:0] rows [0:255];
    always_ff @(posedge clk) begin
        if (append) rows[write_addr] <= field;
        if (append && write_addr == 0) current <= field;
        if (advance) current <= rows[next_row];
    end
endmodule
