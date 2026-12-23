// Four byte-wide synchronous RAMs share a single word address.
// Issue a read once, then hold data until its consumer can advance.
// Reads and writes use distinct edges, including in-place vector adds.
module scratch_bram (
    input wire clk, reset, request, accept,
    input wire [16:0] raddr, waddr,
    input wire [31:0] value,
    input wire put_word, put_byte,
    output logic valid,
    output wire [31:0] word_out,
    output wire [7:0] byte_out
);
    wire fetch = request && !valid && !reset;
    wire [14:0] address = fetch ? raddr[16:2] : waddr[16:2];
    wire [3:0] enables = reset || fetch ? 0 : put_word ? 15 : put_byte ? 1 << waddr[1:0] : 0;
    wire [7:0] d1 = put_word ? value[15:8] : value[7:0];
    wire [7:0] d2 = put_word ? value[23:16] : value[7:0];
    wire [7:0] d3 = put_word ? value[31:24] : value[7:0];
    logic [7:0] ram0 [0:32767];
    logic [7:0] ram1 [0:32767];
    logic [7:0] ram2 [0:32767];
    logic [7:0] ram3 [0:32767];
    logic [7:0] q0, q1, q2, q3;
    logic [1:0] select_byte;
    assign word_out = q0 | (q1 << 8) | (q2 << 16) | (q3 << 24);
    assign byte_out = select_byte == 0 ? q0 : select_byte == 1 ? q1 : select_byte == 2 ? q2 : q3;
    always_ff @(posedge clk) begin
        if (enables[0]) ram0[address] <= value[7:0];
        if (enables[1]) ram1[address] <= d1;
        if (enables[2]) ram2[address] <= d2;
        if (enables[3]) ram3[address] <= d3;
        if (fetch) q0 <= ram0[address];
        if (fetch) q1 <= ram1[address];
        if (fetch) q2 <= ram2[address];
        if (fetch) q3 <= ram3[address];
        if (fetch) select_byte <= raddr[1:0];
        if (fetch) valid <= 1;
        if (valid && accept) valid <= 0;
        if (reset) valid <= 0;
    end
endmodule
