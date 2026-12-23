// Four little-endian bytes per frame. The serializer owns the previous
// frame until its last symbol is accepted. Never accept a byte while busy.
module peer_tx (
    input wire clk, reset, push, ready,
    input wire [7:0] data, local_id, remote_id,
    input wire [3:0] lanes,
    output wire [3:0] width,
    output wire [7:0] symbols,
    output wire valid, space, idle,
    output logic [15:0] sent
);
    logic [1:0] offset;
    logic [31:0] payload;
    wire [6:0] remaining;
    wire supported = lanes == 1 || lanes == 2 || lanes == 4 || lanes == 8;
    assign space = !reset && supported && remaining == 0;
    assign idle = remaining == 0 && offset == 0;
    wire take = push && space;
    wire launch = take && offset == 3;
    wire [31:0] merged = (offset == 0 ? 0 : payload) | (data << (offset * 8));
    wire [63:0] frame = ((64'd0 + local_id) << 56) | ((64'd0 + remote_id) << 48) | ((64'd0 + sent) << 32) | merged;
    link_tx serializer (.clk(clk), .reset(reset), .launch(launch), .ready(ready), .frame(frame), .lanes(lanes), .width(width), .remaining(remaining), .symbols(symbols), .valid(valid));
    always_ff @(posedge clk) begin
        if (take) payload <= merged;
        if (take) offset <= offset + 1;
        if (launch) sent <= sent + 1;
        if (reset) offset <= 0;
        if (reset) sent <= 0;
        if (reset) payload <= 0;
    end
endmodule
