// Allocate independent output tiles. A rejected transfer leaves the ID stable.
module cluster_dispatch (
    input wire clk,
    input wire reset,
    input wire ready,
    input wire [31:0] clusters,
    input wire [31:0] tiles,
    output logic [31:0] endpoint,
    output logic [31:0] tile,
    output wire valid
);
    assign valid = tile < tiles && clusters != 0;
    always_ff @(posedge clk) begin
        if (ready && valid) endpoint <= endpoint + 1 == clusters ? 0 : endpoint + 1;
        if (ready && valid) tile <= tile + 1;
        if (reset) endpoint <= 0;
        if (reset) tile <= 0;
    end
endmodule
