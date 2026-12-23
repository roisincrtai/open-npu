// Register and completion plane. Never abandon outstanding AXI work on a
// doorbell error. A software restart is allowed only before launch or at
// a terminal boundary. System reset must be shared with the memory adapter.
module device_control (
    input wire clk, reset, req_valid, cpl_ready,
    input wire [13:0] bar_page,
    input wire [15:0] completer,
    input wire [31:0] req0, req1, req2, data,
    output wire req_ready, cpl_valid,
    output wire [31:0] cpl0, cpl1, cpl2, payload,
    input wire available, complete, fault,
    input wire [31:0] tick, bytes, steps, stalls, pci, gb, bits,
    output wire [37:0] window_base,
    output wire clear, valid, last, error, irq,
    output wire [31:0] op, dst, a, b, m, n, k, shift
);
    wire read_req, write_req, legal, image;
    wire [17:0] offset;
    wire [31:0] translated = req2[31:18] == bar_page ? 32'h80000000 | req2[17:0] : 0;
    pcie_request decode (
        .valid(req_valid), .reset(reset), .blocked(cpl_valid), .dw0(req0),
        .dw1(req1), .dw2(translated), .ready(req_ready), .read_req(read_req),
        .write_req(write_req), .legal(legal), .image(image), .offset(offset)
    );
    logic rejected, launched, locked;
    logic [31:0] low;
    logic [5:0] high;
    assign window_base = ((38'd0 + high) << 32) | low;
    wire write_en = write_req && legal;
    wire restart = write_en && offset == 12 && data == 1 && (!launched || complete || fault);
    assign clear = reset || restart;
    wire set_low = write_en && offset == 68 && !locked && data[2:0] == 0;
    wire set_high = write_en && offset == 72 && !locked && data < 64;
    wire stage = write_en && offset >= 32 && offset < 64;
    wire ring = write_en && offset == 64;
    wire submit, invalid;
    wire [2:0] field = offset[4:2];
    pcie_descriptor staging (
        .clk(clk), .reset(clear), .stage(stage), .ring(ring),
        .available(available), .field(field), .data(data), .submit(submit),
        .last(last), .error(invalid), .op(op), .dst(dst),
        .a(a), .b(b), .m(m), .n(n), .k(k), .shift(shift)
    );
    assign valid = submit && !rejected;
    assign error = rejected || fault;
    assign irq = complete || error;
    wire [31:0] status = available | (complete << 1) | (error << 2) | ((launched && !complete && !fault) << 3);
    wire readable = offset == 0 || offset == 4 || offset == 8 || offset == 16 || offset == 20 || offset == 24 || offset == 28 || offset == 68 || offset == 72 || offset == 76 || offset == 80;
    wire supported = legal && readable;
    wire [31:0] result = offset == 0 ? 32'h55504e4f : offset == 4 ? status : offset == 8 ? tick : offset == 16 ? bytes : offset == 20 ? steps : offset == 24 ? stalls : offset == 28 ? pci : offset == 68 ? low : offset == 72 ? high : offset == 76 ? gb : bits;
    pcie_completion reply (
        .clk(clk), .reset(reset), .request(read_req), .supported(supported),
        .ready(cpl_ready), .completer(completer), .requester(req1), .address(req2),
        .data(result), .valid(cpl_valid), .dw0(cpl0), .dw1(cpl1), .dw2(cpl2), .payload(payload)
    );
    wire bad = req_valid && req_ready && !(read_req && supported) && !restart && !stage && !ring && !set_low && !set_high;
    always_ff @(posedge clk) begin
        if (set_low) low <= data;
        if (set_high) high <= data[5:0];
        if (valid) locked <= 1;
        if (valid && last) launched <= 1;
        if (invalid || bad) rejected <= 1;
        if (clear) rejected <= 0;
        if (clear) locked <= 0;
        if (clear) launched <= 0;
        if (clear) low <= 0;
        if (clear) high <= 0;
    end
endmodule
