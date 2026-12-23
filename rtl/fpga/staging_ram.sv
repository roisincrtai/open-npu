// Single-port 64 KiB staging store. The loader owns the port while busy.
// A write never depends on old RAM data. Reset leaves the image intact.
module staging_ram (
    input wire clk, write_en,
    input wire [15:0] addr,
    input wire [7:0] data,
    output logic [7:0] q
);
    logic [7:0] mem [0:65535];
    always_ff @(posedge clk) begin
        if (write_en) mem[addr] <= data;
        if (!write_en) q <= mem[addr];
    end
endmodule
