// Serial board top. Stage the image over UART, start the queue, poll
// status and download results. No peer pins on this single-chip fixture.
module opennpu_board (
    input wire clk, reset_n, rx,
    output wire tx,
    output wire [7:0] led
);
    logic reset_pipe, released;
    wire reset = !reset_n || !released;
    wire [4:0] core_id;
    wire [3:0] next_context;
    wire [15:0] host_addr;
    wire [7:0] host_data, host_q;
    wire run, host_write, change_context;
    serial_bus transport (
        .clk(clk), .reset(reset), .rx(rx), .tx(tx), .status(led), .read_data(host_q),
        .addr(host_addr), .write_en(host_write), .data(host_data), .run(run),
        .core_id(core_id), .new_context(next_context), .change_context(change_context)
    );
    `OPENNPU_CORE_ARRAY
    always_ff @(posedge clk) begin
        if (reset_n) reset_pipe <= 1;
        if (reset_n) released <= reset_pipe;
        if (!reset_n) reset_pipe <= 0;
        if (!reset_n) released <= 0;
        `OPENNPU_CONTEXT_SELECT
    end
endmodule
