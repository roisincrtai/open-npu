// A full frame is held until four DMA reads. Reject lane changes in
// mid-frame, wrong peer identity and missing or reordered sequence numbers.
module peer_rx (
    input wire clk, reset, pop, valid,
    input wire [7:0] symbols, local_id, remote_id,
    input wire [3:0] width,
    output wire ready, available,
    output wire [7:0] data,
    output wire fault,
    output logic [15:0] consumed
);
    logic [1:0] offset;
    logic full;
    logic bad_width;
    logic partial;
    logic [3:0] frozen;
    wire supported = width == 1 || width == 2 || width == 4 || width == 8;
    wire malformed = !supported || (partial && width != frozen);
    wire [63:0] frame;
    wire done;
    assign ready = !reset && !bad_width && !full;
    wire accept = ready && !malformed;
    link_rx deserializer (.clk(clk), .reset(reset), .valid(valid), .ready(accept), .width(width), .symbols(symbols), .received(frame), .done(done));
    wire mismatch = frame[63:56] != remote_id || frame[55:48] != local_id || frame[47:32] != consumed;
    assign fault = bad_width || (full && mismatch);
    assign available = full && !fault && !reset;
    assign data = frame >> (offset * 8);
    wire take = pop && available;
    always_ff @(posedge clk) begin
        if (ready && valid && malformed) bad_width <= 1;
        if (accept && valid) frozen <= width;
        if (accept && valid) partial <= !done;
        if (done) full <= 1;
        if (take) offset <= offset + 1;
        if (take && offset == 3) full <= 0;
        if (take && offset == 3) consumed <= consumed + 1;
        if (reset) full <= 0;
        if (reset) partial <= 0;
        if (reset) bad_width <= 0;
        if (reset) consumed <= 0;
        if (reset) offset <= 0;
    end
endmodule
