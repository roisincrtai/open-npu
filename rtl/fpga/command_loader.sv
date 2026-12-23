// UART RAM bytes 0..8191 contain up to 256 descriptors.
// Byte 8192 holds count minus one. The external image begins at byte 8193.
module command_loader (
    input wire clk, reset, run, ready, completed, error,
    input wire [7:0] data,
    output wire [15:0] addr,
    output wire valid, last, executing, reset_chip,
    output wire [7:0] status,
    output wire [31:0] op, dst, a, b, m, n, k, shift
);
    // Idle, count, fetch, offer, execute, success, failure.
    logic [2:0] phase;
    logic buffered;
    wire count_ready = phase == 1 && buffered;
    wire data_ready = phase == 2 && buffered;
    logic [7:0] entry;
    logic [7:0] final_entry;
    logic [4:0] offset;
    logic [31:0] words [0:7];
    wire [2:0] field = offset[4:2];
    wire [31:0] assembled = (words[field] >> 8) | (data << 24);
    assign status = phase == 0 ? 0 : phase == 5 ? 165 : phase == 6 ? 225 : 1;
    assign reset_chip = reset || phase == 0 || phase == 1 || phase == 6;
    assign addr = phase == 1 ? 8192 : entry * 32 + offset;
    assign executing = phase == 4;
    assign valid = phase == 3;
    assign last = entry == final_entry;
    assign op = words[0];
    assign dst = words[1];
    assign a = words[2];
    assign b = words[3];
    assign m = words[4];
    assign n = words[5];
    assign k = words[6];
    assign shift = words[7];
    wire dma_outside = (op == 1 && (64'd0 + a + m > 57343)) || (op == 2 && (64'd0 + dst + m > 57343));
    wire unsupported = op == 7 || op == 8 || dma_outside;
    always_ff @(posedge clk) begin
        // Hold the byte address for issue and capture on consecutive edges.
        if (phase == 1 || phase == 2) buffered <= !buffered;
        if (reset || run) buffered <= 0;
        if (count_ready) final_entry <= data;
        if (count_ready) phase <= 2;
        if (data_ready) words[field] <= assembled;
        if (data_ready) offset <= offset + 1;
        if (data_ready && offset == 31) phase <= 3;
        if (valid && ready) phase <= last ? 4 : 2;
        if (valid && ready) entry <= entry + 1;
        if (executing && completed) phase <= 5;
        if ((valid && unsupported) || (status == 1 && error && phase != 1)) phase <= 6;
        if (run) entry <= 0;
        if (run) offset <= 0;
        if (run) phase <= 1;
        if (reset) phase <= 0;
    end
endmodule
