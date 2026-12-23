// Portable evaluation boundary. Supply the board clock, reset, memory
// adapter and transceiver interface externally. The chip drives every beat.
module evaluation (
    input wire clk, reset,
    input wire cmd_valid, cmd_last,
    input wire [31:0] cmd_op, cmd_dst, cmd_a, cmd_b, cmd_m, cmd_n, cmd_k, cmd_shift,
    output wire cmd_ready, fault, finished,
    output wire [31:0] tick, dma_bytes, mac_steps, stall_cycles,
    input wire [37:0] window_base, capacity,
    output wire req_valid, req_write,
    input wire req_ready,
    output wire [37:0] req_addr,
    output wire [63:0] req_data,
    output wire [7:0] req_mask,
    input wire rsp_valid, rsp_error,
    input wire [63:0] rsp_data,
    output wire rsp_ready,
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
    wire pending, writing, permit, idle, error, complete, trap, mem_fault;
    wire [31:0] pc, index, addr, length;
    wire [7:0] outgoing, incoming;
    wire [15:0] sent, consumed;
    wire [3:0] state;
    wire ready, busy, done, launch, store, load, mac_step;
    wire use_bram = 1;
    opennpu die (.bram(use_bram),
        .clk(clk), .reset(reset), .host_ready(permit), .cmd_valid(cmd_valid),
        .dma_pending(pending), .dma_writing(writing), .dma_length(length),
        .cmd_last(cmd_last), .cmd_op(cmd_op), .cmd_dst(cmd_dst), .cmd_a(cmd_a),
        .cmd_b(cmd_b), .cmd_m(cmd_m), .cmd_n(cmd_n), .cmd_k(cmd_k), .cmd_shift(cmd_shift),
        .cmd_ready(cmd_ready), .fault(error), .tick(tick), .dma_bytes(dma_bytes),
        .mac_steps(mac_steps), .stall_cycles(stall_cycles), .host_byte(incoming), .pc(pc),
        .index(index), .host_addr(addr), .ready(ready), .trap(trap),
        .busy(busy), .done(done), .launch(launch), .finished(complete),
        .store_host(store), .read_host(load), .mac_step(mac_step), .byte_out(outgoing),
        .state(state), .local_id(local_id), .remote_id(remote_id), .tx_lanes(tx_lanes),
        .tx_ready(tx_ready), .tx_valid(tx_valid), .tx_symbols(tx_symbols), .tx_width(tx_width),
        .rx_valid(rx_valid), .rx_symbols(rx_symbols), .rx_width(rx_width), .rx_ready(rx_ready),
        .sent(sent), .consumed(consumed)
    );
    wire advance = store || load;
    external_dma channel (
        .clk(clk), .reset(reset), .pending(pending), .writing(writing), .advance(advance),
        .offset(addr), .length(length), .window_base(window_base), .capacity(capacity),
        .byte_in(outgoing), .byte_out(incoming), .permit(permit), .idle(idle),
        .fault(mem_fault), .req_valid(req_valid), .req_ready(req_ready),
        .req_write(req_write), .req_addr(req_addr), .req_data(req_data), .req_mask(req_mask),
        .rsp_valid(rsp_valid), .rsp_error(rsp_error), .rsp_data(rsp_data), .rsp_ready(rsp_ready)
    );
    assign fault = mem_fault || error || trap;
    assign finished = complete && idle && !fault;
endmodule
