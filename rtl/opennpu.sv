// OpenNPU compute chip. External memory and open-link use independent
// handshakes. All state changes on clk. Hold IDs and tx_lanes through a job.
module opennpu (
    input wire clk, reset, host_ready, bram,
    output wire dma_pending, dma_writing,
    output wire [31:0] dma_length,
    input wire cmd_valid, cmd_last,
    input wire [31:0] cmd_op, cmd_dst, cmd_a, cmd_b, cmd_m, cmd_n, cmd_k, cmd_shift,
    output wire cmd_ready, fault,
    output wire [31:0] tick, dma_bytes, mac_steps, stall_cycles,
    input wire [7:0] host_byte,
    output wire [31:0] pc, index, host_addr,
    output wire ready, trap, busy, done, launch, finished, store_host, read_host, mac_step,
    output wire [7:0] byte_out,
    output wire [3:0] state,
    input wire [7:0] local_id, remote_id,
    input wire [3:0] tx_lanes,
    input wire tx_ready,
    output wire tx_valid,
    output wire [7:0] tx_symbols,
    output wire [3:0] tx_width,
    input wire rx_valid,
    input wire [7:0] rx_symbols,
    input wire [3:0] rx_width,
    output wire rx_ready,
    output wire [15:0] sent, consumed
);
    wire push, pop, space, available, tx_idle, link_fault;
    wire [7:0] peer_in;
    wire queue_fault, retired;
    peer_rx ingress (
        .clk(clk), .reset(reset), .pop(pop), .valid(rx_valid),
        .symbols(rx_symbols), .local_id(local_id), .remote_id(remote_id), .width(rx_width),
        .ready(rx_ready), .available(available), .data(peer_in), .fault(link_fault),
        .consumed(consumed)
    );
    chip compute (
        .bram(bram),
        .clk(clk), .reset(reset), .host_ready(host_ready), .peer_can_send(space),
        .dma_pending(dma_pending), .dma_writing(dma_writing), .dma_length(dma_length),
        .peer_has_data(available), .peer_in(peer_in), .peer_push(push), .peer_pop(pop),
        .cmd_valid(cmd_valid), .cmd_last(cmd_last), .cmd_op(cmd_op), .cmd_dst(cmd_dst),
        .cmd_a(cmd_a), .cmd_b(cmd_b), .cmd_m(cmd_m), .cmd_n(cmd_n),
        .cmd_k(cmd_k), .cmd_shift(cmd_shift), .cmd_ready(cmd_ready), .fault(queue_fault),
        .tick(tick), .dma_bytes(dma_bytes), .mac_steps(mac_steps), .stall_cycles(stall_cycles),
        .host_byte(host_byte), .pc(pc), .index(index), .host_addr(host_addr),
        .ready(ready), .trap(trap), .busy(busy), .done(done),
        .launch(launch), .finished(retired), .store_host(store_host), .read_host(read_host),
        .mac_step(mac_step), .byte_out(byte_out), .state(state)
    );
    peer_tx egress (
        .clk(clk), .reset(reset), .push(push), .ready(tx_ready),
        .data(byte_out), .local_id(local_id), .remote_id(remote_id), .lanes(tx_lanes),
        .width(tx_width), .symbols(tx_symbols), .valid(tx_valid), .space(space),
        .idle(tx_idle), .sent(sent)
    );
    assign fault = queue_fault || link_fault;
    assign finished = retired && tx_idle && !fault && !trap;
endmodule
