// Independent queue, monitor, compute array and DMA port per serial core.
// Contexts select private staging banks. Selection is held while executing.
module serial_core (
    input wire clk, reset, run, host_write,
    input wire [3:0] context_id,
    input wire [15:0] host_addr,
    input wire [7:0] host_data,
    output wire [7:0] host_q, led
);
    logic fetched;
    wire need_image, permit;
    wire [15:0] loader_addr;
    wire [31:0] addr;
    wire [7:0] input_byte, output_byte;
    wire execute, store;
    wire [15:0] chip_addr = execute ? 8193 + addr : loader_addr;
    wire write_en = execute && store;
    wire locked = led == 1;
    wire wr = locked ? write_en : host_write;
    wire [15:0] location = locked ? chip_addr : host_addr;
    wire [7:0] wr_data = locked ? output_byte : host_data;
    assign host_q = input_byte;
    `OPENNPU_CONTEXT_BANKS
    wire available, complete, fault, trap;
    wire error = fault || trap;
    wire valid, last, reset_chip;
    wire [31:0] op, dst, a, b, m, n, k, shift;
    command_loader loader (
        .clk(clk), .reset(reset), .run(run), .ready(available),
        .completed(complete), .error(error), .data(input_byte), .addr(loader_addr),
        .valid(valid), .last(last), .executing(execute), .reset_chip(reset_chip),
        .status(led), .op(op), .dst(dst), .a(a), .b(b), .m(m), .n(n), .k(k), .shift(shift)
    );
    wire [31:0] tick, bytes, steps, stalls, pc, index, length;
    wire [7:0] symbols;
    wire [15:0] sent, consumed;
    wire [3:0] state, width;
    wire ready, busy, done, launch, load, mac_step, pending, writing, tx_valid, rx_ready;
    wire low = 0;
    wire [7:0] idle_data = 0;
    wire [3:0] lanes = 1;
    assign need_image = execute && pending && !writing;
    assign permit = execute && (!need_image || fetched);

    opennpu die (
        .clk(clk), .reset(reset_chip), .host_ready(permit), .cmd_valid(valid),
        .dma_pending(pending), .dma_writing(writing), .dma_length(length),
        .cmd_last(last), .cmd_op(op), .cmd_dst(dst), .cmd_a(a),
        .cmd_b(b), .cmd_m(m), .cmd_n(n), .cmd_k(k), .cmd_shift(shift),
        .cmd_ready(available), .fault(fault), .tick(tick), .dma_bytes(bytes),
        .mac_steps(steps), .stall_cycles(stalls), .host_byte(input_byte), .pc(pc),
        .index(index), .host_addr(addr), .ready(ready), .trap(trap),
        .busy(busy), .done(done), .launch(launch), .finished(complete),
        .store_host(store), .read_host(load), .mac_step(mac_step), .byte_out(output_byte),
        .state(state), .local_id(idle_data), .remote_id(idle_data), .tx_lanes(lanes),
        .tx_ready(low), .tx_valid(tx_valid), .tx_symbols(symbols), .tx_width(width),
        .rx_valid(low), .rx_symbols(idle_data), .rx_width(lanes), .rx_ready(rx_ready),
        .sent(sent), .consumed(consumed)
    );
    always_ff @(posedge clk) begin
        if (need_image) fetched <= 1;
        if (load || !need_image || reset) fetched <= 0;
    end
endmodule
