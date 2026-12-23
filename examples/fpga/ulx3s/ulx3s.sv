// Fixed known-answer image for FPGA bring-up. Assert reset_n low before running.
module ulx3s (
    input wire clk,
    input wire reset_n,
    output wire [7:0] led
);
    wire reset = !reset_n;
    wire ready = 1;
    wire [31:0] count = 5;
    wire [31:0] pc;
    wire trap;
    wire busy;
    wire done;
    wire launch;
    wire finished;
    wire [31:0] index;
    wire [31:0] host_addr;
    wire store_host;
    wire read_host;
    wire [7:0] byte_out;
    wire mac_step;
    wire [3:0] state;
    wire [31:0] op = index == 0 ? 1 : index == 1 ? 3 : index == 2 ? 4 : index == 3 ? 5 : 2;
    wire [31:0] dst = index == 1 || index == 2 ? 32 : index == 3 ? 56 : 0;
    wire [31:0] a = index < 2 ? 0 : index < 4 ? 32 : 56;
    wire [31:0] b = index == 1 ? 8 : index == 2 ? 20 : 0;
    wire [31:0] m = index == 0 ? 32 : index < 3 ? 2 : 6;
    wire [31:0] n = index == 1 || index == 2 ? 3 : 0;
    wire [31:0] k = index == 1 ? 4 : 0;
    wire [4:0] scale = 1;
    wire [31:0] rom0 = 32'h0105fd02;
    wire [31:0] rom1 = 32'h04fe0001;
    wire [31:0] rom2 = 32'h0403fe01;
    wire [31:0] rom3 = 32'h03fefa05;
    wire [31:0] rom4 = 32'hfc000701;
    wire [31:0] rom5 = 32'h00000003;
    wire [31:0] rom6 = 32'h00000002;
    wire [31:0] rom7 = 32'hffffffff;
    wire [31:0] rom = host_addr[4:2] == 0 ? rom0 : host_addr[4:2] == 1 ? rom1 : host_addr[4:2] == 2 ? rom2 : host_addr[4:2] == 3 ? rom3 : host_addr[4:2] == 4 ? rom4 : host_addr[4:2] == 5 ? rom5 : host_addr[4:2] == 6 ? rom6 : rom7;
    wire [7:0] host_byte = rom >> (host_addr[1:0] * 8);
    wire use_bram = 1;
    npu_soc dut (.bram(use_bram),.clk(clk), .reset(reset), .ready(ready), .count(count), .op(op), .dst(dst), .a(a), .b(b), .m(m), .n(n), .k(k), .scale(scale), .host_byte(host_byte), .pc(pc), .trap(trap), .busy(busy), .done(done), .launch(launch), .finished(finished), .index(index), .host_addr(host_addr), .store_host(store_host), .read_host(read_host), .byte_out(byte_out), .mac_step(mac_step), .state(state));
    wire [7:0] expected = host_addr == 0 ? 251 : host_addr == 1 ? 255 : host_addr == 2 ? 12 : host_addr == 3 ? 18 : host_addr == 4 ? 253 : 248;
    logic failed;
    logic [3:0] checked;
    assign led = failed ? 225 : finished && checked == 6 ? 165 : 1;
    always_ff @(posedge clk) begin
        if (store_host) checked <= checked + 1;
        if (trap || (store_host && (byte_out != expected || host_addr != checked))) failed <= 1;
        if (reset) failed <= 0;
        if (reset) checked <= 0;
    end
endmodule
