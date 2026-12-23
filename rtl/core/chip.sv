// Clocked PCI compute top. The host can stall the interface but cannot
// advance the profile clock or override the programmed issue duty cycle.
module chip (
    input wire clk, reset, host_ready, bram,
    input wire peer_can_send, peer_has_data,
    input wire [7:0] peer_in,
    output wire peer_push, peer_pop,
    output wire dma_pending, dma_writing,
    output wire [31:0] dma_length,
    input wire cmd_valid, cmd_last,
    input wire [31:0] cmd_op, cmd_dst, cmd_a, cmd_b, cmd_m, cmd_n, cmd_k, cmd_shift,
    output wire cmd_ready,
    output logic fault,
    output logic [31:0] tick, dma_bytes, mac_steps, stall_cycles,
    input wire [7:0] host_byte,
    output wire [31:0] pc, index, host_addr,
    output wire ready, trap, busy, done, launch, finished, store_host, read_host, mac_step,
    output wire [7:0] byte_out,
    output wire [3:0] state
);
    // An accepted last beat seals all eight banks until the next reset.
    logic [31:0] count;
    logic sealed;
    assign cmd_ready = !reset && !sealed && !fault && count < 256;
    wire accept_cmd = cmd_valid && cmd_ready;
    wire invalid;
    descriptor_guard guard (
        .op(cmd_op), .dst(cmd_dst), .a(cmd_a), .b(cmd_b),
        .m(cmd_m), .n(cmd_n), .k(cmd_k), .shift(cmd_shift), .invalid(invalid)
    );
    wire bad_cmd = invalid || (count == 255 && !cmd_last);
    wire append = accept_cmd && !bad_cmd;
    wire core_reset = reset || !sealed;
    wire [7:0] addr = count[7:0];
    // Fetch the following row on the exact edge that retires its predecessor.
    // The full-width comparison prevents a terminal wrap from 255 to zero.
    wire step_row = !core_reset && done && index + 1 < count;
    wire [7:0] next_row = index + 1;
    wire [31:0] op, dst, a, b, m, n, k, shift;
    command_bank bank_op (
        .clk(clk), .append(append), .advance(step_row), .write_addr(addr),
        .next_row(next_row), .field(cmd_op), .current(op)
    );
    command_bank bank_dst (
        .clk(clk), .append(append), .advance(step_row), .write_addr(addr),
        .next_row(next_row), .field(cmd_dst), .current(dst)
    );
    command_bank bank_a (
        .clk(clk), .append(append), .advance(step_row), .write_addr(addr),
        .next_row(next_row), .field(cmd_a), .current(a)
    );
    command_bank bank_b (
        .clk(clk), .append(append), .advance(step_row), .write_addr(addr),
        .next_row(next_row), .field(cmd_b), .current(b)
    );
    command_bank bank_m (
        .clk(clk), .append(append), .advance(step_row), .write_addr(addr),
        .next_row(next_row), .field(cmd_m), .current(m)
    );
    command_bank bank_n (
        .clk(clk), .append(append), .advance(step_row), .write_addr(addr),
        .next_row(next_row), .field(cmd_n), .current(n)
    );
    command_bank bank_k (
        .clk(clk), .append(append), .advance(step_row), .write_addr(addr),
        .next_row(next_row), .field(cmd_k), .current(k)
    );
    command_bank bank_shift (
        .clk(clk), .append(append), .advance(step_row), .write_addr(addr),
        .next_row(next_row), .field(cmd_shift), .current(shift)
    );
    wire [4:0] scale = shift[4:0];
    wire complete;
    assign finished = sealed && complete;
    wire permitted;
    wire [31:0] cores;
    wire [31:0] contexts;
    wire [31:0] packed_bits;
    wire [31:0] hbm_gb;
    wire [31:0] pci;
    wire [31:0] chips;
    wire [31:0] mhz;
    wire [31:0] cap;
    wire [31:0] active;
    chip_profile profile (
        .tick(tick), .ready(permitted), .cores(cores), .contexts(contexts),
        .packed_bits(packed_bits), .hbm_gb(hbm_gb), .pci(pci), .chips(chips),
        .mhz(mhz), .cap(cap), .active(active)
    );
    // Peer transfers use the same byte address generator as external DMA.
    wire sending = op == 7;
    wire receiving = op == 8;
    wire [31:0] operation = sending ? 2 : receiving ? 1 : op;
    wire [31:0] source = receiving ? 0 : a;
    wire [31:0] target = receiving ? a : dst;
    wire [7:0] load_data = receiving ? peer_in : host_byte;
    wire dma_out, dma_in;
    wire service = sending ? peer_can_send : receiving ? peer_has_data : host_ready;
    assign dma_pending = !core_reset && state == 1 && (op == 1 || op == 2);
    assign dma_writing = op == 2;
    assign dma_length = m;
    assign ready = service && permitted && !core_reset;
    assign store_host = dma_out && !sending;
    assign read_host = dma_in && !receiving;
    assign peer_push = dma_out && sending;
    assign peer_pop = dma_in && receiving;
    npu_soc soc (
        .bram(bram),
        .clk(clk), .reset(core_reset), .ready(ready), .count(count),
        .op(operation), .dst(target), .a(source), .b(b),
        .m(m), .n(n), .k(k), .scale(scale),
        .host_byte(load_data), .pc(pc), .trap(trap), .busy(busy),
        .done(done), .launch(launch), .finished(complete), .index(index),
        .host_addr(host_addr), .store_host(dma_out), .read_host(dma_in), .byte_out(byte_out),
        .mac_step(mac_step), .state(state)
    );
    always_ff @(posedge clk) begin
        if (append) count <= count + 1;
        if (append && cmd_last) sealed <= 1;
        if (accept_cmd && bad_cmd) fault <= 1;
        if (reset) count <= 0;
        if (reset) sealed <= 0;
        if (reset) fault <= 0;
        if (!core_reset && !finished) tick <= tick + 1;
        if (read_host || store_host) dma_bytes <= dma_bytes + 1;
        if (mac_step) mac_steps <= mac_steps + 1;
        if (busy && !ready) stall_cycles <= stall_cycles + 1;
        if (reset) tick <= 0;
        if (reset) dma_bytes <= 0;
        if (reset) mac_steps <= 0;
        if (reset) stall_cycles <= 0;
    end
endmodule
