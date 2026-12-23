// Transaction-layer bring-up top. Assumes an assigned 256 KiB BAR at
// 0x80000000. Configuration space and data-link / electrical PHY are external.
module opennpu_pcie (
    input wire clk, reset, req_valid, cpl_ready,
    input wire [15:0] completer,
    input wire [31:0] req0, req1, req2, data,
    output wire req_ready, cpl_valid,
    output wire [31:0] cpl0, cpl1, cpl2, payload,
    output logic rejected,
    output wire complete, error,
    input wire [7:0] local_id, remote_id,
    input wire [3:0] tx_lanes,
    input wire tx_ready,
    output wire tx_valid,
    output wire [7:0] tx_symbols,
    output wire [3:0] tx_width,
    input wire rx_valid,
    input wire [7:0] rx_symbols,
    input wire [3:0] rx_width,
    output wire rx_ready
);
    logic pending;
    logic [31:0] saved_tag, saved_addr;
    wire blocked = pending || cpl_valid;
    wire read_req, write_req, legal, image;
    wire [17:0] offset;
    pcie_request decode (
        .valid(req_valid), .reset(reset), .blocked(blocked), .dw0(req0),
        .dw1(req1), .dw2(req2), .ready(req_ready), .read_req(read_req),
        .write_req(write_req), .legal(legal), .image(image), .offset(offset)
    );
    wire write_en = write_req && legal;
    wire restart = write_en && offset == 12 && data == 1;
    wire clear = reset || restart;
    wire stage = write_en && offset >= 32 && offset < 64;
    wire ring = write_en && offset == 64;
    wire [2:0] field = offset[4:2];
    wire available, submit, last, invalid;
    wire [31:0] op, dst, a, b, m, n, k, shift;
    pcie_descriptor staging (
        .clk(clk), .reset(clear), .stage(stage), .ring(ring),
        .available(available), .field(field), .data(data), .submit(submit),
        .last(last), .error(invalid), .op(op), .dst(dst),
        .a(a), .b(b), .m(m), .n(n), .k(k), .shift(shift)
    );
    wire [31:0] tick, bytes, steps, stalls, pc, index, addr;
    wire [7:0] input_byte, output_byte;
    wire [15:0] sent, consumed;
    wire [3:0] state;
    wire ready, trap, busy, done, launch, store, load, mac_step, fault;
    wire outside = (op == 1 && (64'd0 + a + m > 131072)) || (op == 2 && (64'd0 + dst + m > 131072));
    wire admit = submit && !outside && !rejected;
    wire valid_beat, mem_fault, mem_active, mem_last;
    wire dma_pending, dma_writing;
    wire [31:0] dma_length;
    wire host_ready = !clear && (!dma_pending || valid_beat);
    wire use_bram = 1;
    opennpu die (.bram(use_bram),
        .clk(clk), .reset(clear), .host_ready(host_ready), .cmd_valid(admit),
        .dma_pending(dma_pending), .dma_writing(dma_writing), .dma_length(dma_length),
        .cmd_last(last), .cmd_op(op), .cmd_dst(dst), .cmd_a(a),
        .cmd_b(b), .cmd_m(m), .cmd_n(n), .cmd_k(k), .cmd_shift(shift),
        .cmd_ready(available), .fault(fault), .tick(tick), .dma_bytes(bytes),
        .mac_steps(steps), .stall_cycles(stalls), .host_byte(input_byte), .pc(pc),
        .index(index), .host_addr(addr), .ready(ready), .trap(trap),
        .busy(busy), .done(done), .launch(launch), .finished(complete),
        .store_host(store), .read_host(load), .mac_step(mac_step), .byte_out(output_byte),
        .state(state), .local_id(local_id), .remote_id(remote_id), .tx_lanes(tx_lanes),
        .tx_ready(tx_ready), .tx_valid(tx_valid), .tx_symbols(tx_symbols), .tx_width(tx_width),
        .rx_valid(rx_valid), .rx_symbols(rx_symbols), .rx_width(rx_width), .rx_ready(rx_ready),
        .sent(sent), .consumed(consumed)
    );
    wire [16:0] bar_addr = pending ? saved_addr[16:0] : offset[16:0];
    wire [31:0] word_out;
    wire image_write = write_en && image && available;
    wire image_read = read_req && legal && image && (available || complete);
    wire begin_dma = dma_pending && !mem_active;
    wire advance = store || load;
    wire [3:0] mask = 15;
    burst_channel exchange (
        .clk(clk), .reset(clear), .start(begin_dma), .write_mode(dma_writing),
        .base(addr), .length(dma_length), .write_byte(output_byte), .advance(advance),
        .read_byte(input_byte), .beat_valid(valid_beat), .last(mem_last),
        .active(mem_active), .fault(mem_fault), .setup_read(image_read),
        .setup_write(image_write), .setup_addr(bar_addr), .setup_data(data),
        .setup_mask(mask), .setup_q(word_out)
    );
    wire readable = offset == 0 || offset == 4 || offset == 8 || offset == 16 || offset == 20 || offset == 24;
    wire supported = legal && (readable || (image && (available || complete)));
    wire [31:0] status = available | (complete << 1) | (error << 2) | (busy << 3);
    wire [31:0] reg_data = offset == 0 ? 32'h55504e4f : offset == 4 ? status : offset == 8 ? tick : offset == 16 ? bytes : offset == 20 ? steps : stalls;
    wire [31:0] read_data = pending ? word_out : reg_data;
    wire respond = pending || (read_req && !image_read);
    wire reply_ok = pending || supported;
    wire [31:0] reply_tag = pending ? saved_tag : req1;
    wire [31:0] reply_addr = pending ? saved_addr : req2;
    pcie_completion reply (
        .clk(clk), .reset(reset), .request(respond), .supported(reply_ok),
        .ready(cpl_ready), .completer(completer), .requester(reply_tag), .address(reply_addr),
        .data(read_data), .valid(cpl_valid), .dw0(cpl0), .dw1(cpl1), .dw2(cpl2), .payload(payload)
    );
    wire bad_access = req_valid && req_ready && !(read_req && supported) && !restart && !stage && !ring && !image_write;
    assign error = rejected || trap || fault || mem_fault;
    always_ff @(posedge clk) begin
        if (pending || reset) pending <= 0;
        if (image_read) pending <= 1;
        if (image_read) saved_tag <= req1;
        if (image_read) saved_addr <= req2;
        if ((outside && submit) || invalid || bad_access || ((store || load) && addr >= 131072)) rejected <= 1;
        if (clear) rejected <= 0;
    end
endmodule
