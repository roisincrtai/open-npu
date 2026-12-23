// FPGA staging RAM shared between the UART, loader and DMA. 25 MHz clock, 115200 baud, 8N1.
// Request 0x57 address_hi address_lo data or 0x52 address_hi address_lo.
// Each write returns ACK (6). A read returns one byte.
module fpga_uart (
    input wire clk,
    input wire reset,
    input wire rx,
    input wire [15:0] chip_addr,
    input wire chip_write,
    input wire [7:0] chip_data, status,
    output wire [7:0] chip_q,
    output wire run,
    output wire tx
);
    logic sync1;
    logic sync2;
    logic [8:0] timer;
    logic [3:0] bitno;
    logic [7:0] data;
    logic [1:0] phase;
    logic writing;
    logic [15:0] address;
    logic returning;
    logic [9:0] txword;
    logic [8:0] divider;
    logic [3:0] left;
    wire start = bitno == 0 && !sync2;
    wire sample = bitno != 0 && timer == 0;
    wire complete = sample && bitno == 10;
    wire valid = complete && sync2 && left == 0;
    wire command = valid && phase == 0;
    wire store = valid && phase == 3;
    wire fetch = valid && phase == 2 && !writing;
    wire [15:0] location = (address & 65280) | data;
    wire locked = status == 1;
    assign run = command && data == 71 && !locked;
    wire ram_write = !reset && (locked ? chip_write : store);
    wire [15:0] ram_addr = locked ? chip_addr : store ? address : location;
    wire [7:0] ram_data = locked ? chip_data : data;
    staging_ram image (
        .clk(clk), .write_en(ram_write), .addr(ram_addr), .data(ram_data), .q(chip_q)
    );
    wire query = command && data == 83;
    wire respond = store || returning || (fetch && locked) || query || (command && data == 71);
    wire [7:0] reply = query ? status : locked ? 21 : store || run ? 6 : chip_q;
    assign tx = left == 0 ? 1 : txword[0];
    always_ff @(posedge clk) begin
        if (!reset) sync1 <= rx;
        if (!reset) sync2 <= sync1;
        if (start) bitno <= 1;
        if (start) timer <= 108;
        if (bitno != 0 && timer != 0) timer <= timer - 1;
        if (sample) timer <= 216;
        if (sample) bitno <= bitno == 10 || (bitno == 1 && sync2) ? 0 : bitno + 1;
        if (sample && bitno >= 2 && bitno < 10) data <= (data >> 1) | (sync2 << 7);
        if (command) writing <= data == 87;
        if (command) phase <= data == 87 || data == 82 ? 1 : 0;
        if (valid && phase == 1) address <= data << 8;
        if (valid && phase == 1) phase <= 2;
        if (valid && phase == 2) address <= location;
        if (valid && phase == 2) phase <= writing ? 3 : 0;
        if (!reset) returning <= fetch && !locked;
        if (reset) returning <= 0;
        if (store || (complete && !sync2)) phase <= 0;
        if (respond) txword <= 512 | (reply << 1);
        if (respond) left <= 10;
        if (respond) divider <= 216;
        if (left != 0 && divider != 0) divider <= divider - 1;
        if (left != 0 && divider == 0) divider <= 216;
        if (left != 0 && divider == 0) left <= left - 1;
        if (left != 0 && divider == 0) txword <= txword >> 1;
        if (reset) sync1 <= 1;
        if (reset) sync2 <= 1;
        if (reset) bitno <= 0;
        if (reset) phase <= 0;
        if (reset) left <= 0;
    end
endmodule
