module scratch (
    input wire clk,
    input wire [16:0] raddr,
    input wire [16:0] waddr,
    input wire [31:0] value,
    input wire put_word,
    input wire put_byte,
    output wire [31:0] word_out,
    output wire [7:0] byte_out
);
    logic [31:0] mem [0:32767];
    wire [4:0] shift = waddr[1:0] * 8;
    wire [31:0] old = mem[waddr[16:2]];
    wire [31:0] merged = (old & ~(32'hff << shift)) | ((value & 255) << shift);
    assign word_out = mem[raddr[16:2]];
    assign byte_out = word_out >> (raddr[1:0] * 8);
    always_ff @(posedge clk) begin
        if (put_byte || put_word) mem[waddr[16:2]] <= put_word ? value : merged;
    end
endmodule
