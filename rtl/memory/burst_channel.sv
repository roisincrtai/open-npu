// 128 KiB exchange SRAM. A transaction transfers length consecutive bytes.
// DMA streams one byte per handshake. The setup port loads or reads an
// aligned word when idle. Hold the read address through the response edge.
module burst_channel (
    input wire clk, reset, start, write_mode,
    input wire [31:0] base, length,
    input wire [7:0] write_byte,
    input wire advance,
    output wire [7:0] read_byte,
    output wire beat_valid, last,
    output logic active, fault,
    input wire setup_read, setup_write,
    input wire [16:0] setup_addr,
    input wire [31:0] setup_data,
    input wire [3:0] setup_mask,
    output wire [31:0] setup_q
);
    logic [16:0] cursor;
    logic [17:0] left;
    logic writing;
    logic fetched;
    wire accept = start && !active && !reset && !fault;
    wire bounds = length > 0 && length <= 131072 && base <= 131072 - length;
    wire fetch = active && !writing && !fetched && !reset;
    assign beat_valid = active && !reset && (writing || fetched);
    wire take = advance && beat_valid;
    assign last = take && left == 1;
    wire [16:0] address = active ? cursor : setup_addr;
    wire [12:0] row = address[16:4];
    wire [1:0] bank = address[3:2];
    wire [4:0] shift = address[1:0] * 8;
    wire [31:0] data = active ? write_byte << shift : setup_data;
    wire [3:0] mask = reset ? 0 : active ? (writing && take ? 1 << cursor[1:0] : 0) : setup_write && !start ? setup_mask : 0;
    wire read_en = fetch || (setup_read && !active && !start && !reset);
    wire [3:0] mask0 = bank == 0 ? mask : 0;
    wire rd0 = read_en && bank == 0;
    wire [31:0] q0;
    sram_bank bank0 (.clk(clk), .read_en(rd0), .addr(row), .mask(mask0), .data(data), .q(q0));
    wire [3:0] mask1 = bank == 1 ? mask : 0;
    wire rd1 = read_en && bank == 1;
    wire [31:0] q1;
    sram_bank bank1 (.clk(clk), .read_en(rd1), .addr(row), .mask(mask1), .data(data), .q(q1));
    wire [3:0] mask2 = bank == 2 ? mask : 0;
    wire rd2 = read_en && bank == 2;
    wire [31:0] q2;
    sram_bank bank2 (.clk(clk), .read_en(rd2), .addr(row), .mask(mask2), .data(data), .q(q2));
    wire [3:0] mask3 = bank == 3 ? mask : 0;
    wire rd3 = read_en && bank == 3;
    wire [31:0] q3;
    sram_bank bank3 (.clk(clk), .read_en(rd3), .addr(row), .mask(mask3), .data(data), .q(q3));
    assign setup_q = bank == 0 ? q0 : bank == 1 ? q1 : bank == 2 ? q2 : q3;
    assign read_byte = setup_q >> shift;
    always_ff @(posedge clk) begin
        if (accept && !bounds) fault <= 1;
        if (accept && bounds) active <= 1;
        if (accept) cursor <= base[16:0];
        if (accept) left <= length[17:0];
        if (accept) writing <= write_mode;
        if (fetch) fetched <= 1;
        if (take) cursor <= cursor + 1;
        if (take) left <= left - 1;
        if (take && (cursor[1:0] == 3 || last)) fetched <= 0;
        if (last || reset) active <= 0;
        if (reset) fetched <= 0;
        if (reset) fault <= 0;
    end
endmodule
