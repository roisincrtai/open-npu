// One outstanding AXI4 transfer. The window DMA already aligns addresses
// and forms byte strobes. AW and W can be accepted in either order.
// Use a common reset with the AXI slave, including during an active transfer.
module axi_master (
    input wire clk, reset, req_valid, req_write, rsp_ready,
    input wire [37:0] req_addr,
    input wire [63:0] req_data,
    input wire [7:0] req_mask,
    output wire req_ready,
    output logic rsp_valid, rsp_error,
    output logic [63:0] rsp_data,
    output wire awvalid, wvalid, wlast, bready, arvalid, rready,
    output wire [37:0] awaddr, araddr,
    output wire [7:0] awlen, arlen,
    output wire [2:0] awsize, arsize, awprot, arprot,
    output wire [1:0] awburst, arburst,
    output logic [63:0] wdata,
    output logic [7:0] wstrb,
    input wire awready, wready, bvalid, arready, rvalid, rlast,
    input wire [1:0] bresp, rresp,
    input wire [63:0] rdata
);
    logic [37:0] address;
    logic active, writing, send_addr, send_data;
    assign req_ready = !reset && !active && !rsp_valid;
    wire start = req_ready && req_valid;
    assign awaddr = address;
    assign araddr = address;
    assign awlen = 0;
    assign arlen = 0;
    assign awburst = 1;
    assign arburst = 1;
    assign awsize = 3;
    assign arsize = 3;
    assign awprot = 0;
    assign arprot = 0;
    assign awvalid = !reset && send_addr && writing;
    assign arvalid = !reset && send_addr && !writing;
    assign wvalid = !reset && send_data;
    assign wlast = 1;
    assign bready = !reset && active && writing && !send_addr && !send_data;
    assign rready = !reset && active && !writing && !send_addr;
    wire read_done = rvalid && rready;
    wire write_done = bvalid && bready;
    always_ff @(posedge clk) begin
        if (start) active <= 1;
        if (start) writing <= req_write;
        if (start) address <= req_addr;
        if (start) wdata <= req_data;
        if (start) wstrb <= req_mask;
        if (start) send_addr <= 1;
        if (start) send_data <= req_write;
        if ((awvalid && awready) || (arvalid && arready)) send_addr <= 0;
        if (wvalid && wready) send_data <= 0;
        if (read_done || write_done) active <= 0;
        if (read_done || write_done) rsp_valid <= 1;
        if (read_done) rsp_data <= rdata;
        if (read_done) rsp_error <= rresp != 0 || !rlast;
        if (write_done) rsp_error <= bresp != 0;
        if (rsp_valid && rsp_ready) rsp_valid <= 0;
        if (reset) active <= 0;
        if (reset) writing <= 0;
        if (reset) send_data <= 0;
        if (reset) send_addr <= 0;
        if (reset) rsp_valid <= 0;
        if (reset) rsp_error <= 0;
    end
endmodule
