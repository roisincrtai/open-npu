// Serial board top. Stage the image over UART, start the queue, poll
// status and download results. No peer pins on this single-chip fixture.
module opennpu_board (
    input wire clk, reset_n, rx,
    output wire tx,
    output wire [7:0] led
);
    logic reset_pipe, released;
    wire reset = !reset_n || !released;
    // Assert reset immediately at the next clock. Release after two clocks.
    logic fetched;
    wire need_image, permit;
    wire [15:0] loader_addr;
    wire [31:0] addr;
    wire [7:0] input_byte, output_byte;
    wire execute, store;
    wire [15:0] chip_addr = execute ? 8193 + addr : loader_addr;
    wire write_en = execute && store;
    wire run;
    fpga_uart transport (
        .clk(clk), .reset(reset), .rx(rx), .tx(tx),
        .chip_addr(chip_addr), .chip_write(write_en), .chip_data(output_byte),
        .status(led), .chip_q(input_byte), .run(run)
    );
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
    wire use_bram = 1;
    opennpu die (.bram(use_bram),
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
        if (reset_n) reset_pipe <= 1;
        if (reset_n) released <= reset_pipe;
        if (!reset_n) reset_pipe <= 0;
        if (!reset_n) released <= 0;
        if (need_image) fetched <= 1;
        if (load || !need_image || reset) fetched <= 0;
    end
endmodule
