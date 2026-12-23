// FPGA top for a synchronous 64-bit AXI4 memory controller, one clock domain.
// A fixed transaction ID can be connected externally on buses requiring IDs.
module opennpu_axi (
    input wire clk, reset,
    input wire cmd_valid, cmd_last,
    input wire [31:0] cmd_op, cmd_dst, cmd_a, cmd_b, cmd_m, cmd_n, cmd_k, cmd_shift,
    output wire cmd_ready, fault, finished,
    output wire [31:0] tick, dma_bytes, mac_steps, stall_cycles,
    input wire [37:0] window_base, capacity,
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
    wire req_valid, req_write;
    wire req_ready;
    wire [37:0] req_addr;
    wire [63:0] req_data;
    wire [7:0] req_mask;
    wire rsp_valid, rsp_error;
    wire [63:0] rsp_data;
    wire rsp_ready;
    evaluation accelerator (
        .clk(clk), .reset(reset), .cmd_valid(cmd_valid),
        .cmd_last(cmd_last), .cmd_op(cmd_op), .cmd_dst(cmd_dst),
        .cmd_a(cmd_a), .cmd_b(cmd_b), .cmd_m(cmd_m),
        .cmd_n(cmd_n), .cmd_k(cmd_k), .cmd_shift(cmd_shift),
        .cmd_ready(cmd_ready), .fault(fault), .finished(finished),
        .tick(tick), .dma_bytes(dma_bytes), .mac_steps(mac_steps),
        .stall_cycles(stall_cycles), .window_base(window_base), .capacity(capacity),
        .req_valid(req_valid), .req_write(req_write), .req_ready(req_ready),
        .req_addr(req_addr), .req_data(req_data), .req_mask(req_mask),
        .rsp_valid(rsp_valid), .rsp_error(rsp_error), .rsp_data(rsp_data),
        .rsp_ready(rsp_ready), .local_id(local_id), .remote_id(remote_id),
        .tx_lanes(tx_lanes), .tx_ready(tx_ready), .tx_valid(tx_valid),
        .tx_symbols(tx_symbols), .tx_width(tx_width), .rx_valid(rx_valid),
        .rx_symbols(rx_symbols), .rx_width(rx_width), .rx_ready(rx_ready)
    );
    axi_master memory (
        .clk(clk), .reset(reset), .req_valid(req_valid),
        .req_write(req_write), .rsp_ready(rsp_ready), .req_addr(req_addr),
        .req_data(req_data), .req_mask(req_mask), .req_ready(req_ready),
        .rsp_valid(rsp_valid), .rsp_error(rsp_error), .rsp_data(rsp_data),
        .awvalid(awvalid), .wvalid(wvalid), .wlast(wlast),
        .bready(bready), .arvalid(arvalid), .rready(rready),
        .awaddr(awaddr), .araddr(araddr), .awlen(awlen),
        .arlen(arlen), .awsize(awsize), .arsize(arsize),
        .awprot(awprot), .arprot(arprot), .awburst(awburst),
        .arburst(arburst), .wdata(wdata), .wstrb(wstrb),
        .awready(awready), .wready(wready), .bvalid(bvalid),
        .arready(arready), .rvalid(rvalid), .rlast(rlast),
        .bresp(bresp), .rresp(rresp), .rdata(rdata)
    );
endmodule
