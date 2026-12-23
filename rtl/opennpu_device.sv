// Single clock PCIe transaction interface, AXI4 memory master and peer port.
// The host bridge supplies a 256 KiB BAR base and the assigned completer ID.
// Memory is provisioned outside this top. The profile enforces the aperture.
module opennpu_device (
    input wire clk, reset, req_valid, cpl_ready,
    input wire [13:0] bar_page,
    input wire [15:0] completer,
    input wire [31:0] req0, req1, req2, data,
    output wire req_ready, cpl_valid,
    output wire [31:0] cpl0, cpl1, cpl2, payload,
    output wire complete, error, irq,
    output wire awvalid, wvalid, wlast, bready, arvalid, rready,
    output wire [37:0] awaddr, araddr,
    output wire [7:0] awlen, arlen,
    output wire [2:0] awsize, arsize, awprot, arprot,
    output wire [1:0] awburst, arburst,
    output wire [63:0] wdata,
    output wire [7:0] wstrb,
    input wire awready, wready, bvalid, arready, rvalid, rlast,
    input wire [1:0] bresp, rresp,
    input wire [63:0] rdata,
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
    wire [31:0] tick, bytes, steps, stalls, cores, contexts, bits, gb, pci, chips, mhz, cap, active;
    wire permitted;
    chip_profile profile (
        .tick(tick), .ready(permitted), .cores(cores), .contexts(contexts),
        .packed_bits(bits), .hbm_gb(gb), .pci(pci), .chips(chips),
        .mhz(mhz), .cap(cap), .active(active)
    );
    wire [37:0] capacity = 38'd1000000000 * gb;
    wire [37:0] window_base;
    wire [31:0] op, dst, a, b, m, n, k, shift;
    wire clear, valid, last, available, fault;
    device_control control (
        .clk(clk), .reset(reset), .req_valid(req_valid), .cpl_ready(cpl_ready),
        .bar_page(bar_page), .completer(completer), .req0(req0), .req1(req1),
        .req2(req2), .data(data), .req_ready(req_ready), .cpl_valid(cpl_valid),
        .cpl0(cpl0), .cpl1(cpl1), .cpl2(cpl2), .payload(payload),
        .available(available), .complete(complete), .fault(fault),
        .tick(tick), .bytes(bytes), .steps(steps), .stalls(stalls),
        .pci(pci), .gb(gb), .bits(bits), .window_base(window_base),
        .clear(clear), .valid(valid), .last(last), .error(error), .irq(irq),
        .op(op), .dst(dst), .a(a), .b(b), .m(m), .n(n), .k(k), .shift(shift)
    );
    opennpu_axi accelerator (
        .clk(clk), .reset(clear), .cmd_valid(valid), .cmd_last(last),
        .cmd_op(op), .cmd_dst(dst), .cmd_a(a), .cmd_b(b), .cmd_m(m),
        .cmd_n(n), .cmd_k(k), .cmd_shift(shift), .cmd_ready(available),
        .fault(fault), .finished(complete), .tick(tick), .dma_bytes(bytes),
        .mac_steps(steps), .stall_cycles(stalls), .window_base(window_base), .capacity(capacity),
        .awvalid(awvalid), .wvalid(wvalid), .wlast(wlast),
        .bready(bready), .arvalid(arvalid), .rready(rready),
        .awaddr(awaddr), .araddr(araddr), .awlen(awlen),
        .arlen(arlen), .awsize(awsize), .arsize(arsize),
        .awprot(awprot), .arprot(arprot), .awburst(awburst),
        .arburst(arburst), .wdata(wdata), .wstrb(wstrb),
        .awready(awready), .wready(wready), .bvalid(bvalid),
        .arready(arready), .rvalid(rvalid), .rlast(rlast),
        .bresp(bresp), .rresp(rresp), .rdata(rdata),
        .local_id(local_id), .remote_id(remote_id), .tx_lanes(tx_lanes),
        .tx_ready(tx_ready), .tx_valid(tx_valid), .tx_symbols(tx_symbols), .tx_width(tx_width),
        .rx_valid(rx_valid), .rx_symbols(rx_symbols), .rx_width(rx_width), .rx_ready(rx_ready)
    );
endmodule
