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
    wire [4:0] core_id;
    wire [3:0] context_id;
    wire change, write_en;
    wire [15:0] location;
    wire [7:0] data;
    serial_bus bus (.clk(clk), .reset(reset), .rx(rx), .status(status), .read_data(chip_q),
        .tx(tx), .run(run), .write_en(write_en), .change_context(change), .addr(location),
        .new_context(context_id), .core_id(core_id), .data(data));
    wire locked = status == 1;
    wire ram_write = !reset && (locked ? chip_write : write_en);
    wire [15:0] ram_addr = locked ? chip_addr : location;
    wire [7:0] ram_data = locked ? chip_data : data;
    staging_ram image (
        .clk(clk), .write_en(ram_write), .addr(ram_addr), .data(ram_data), .q(chip_q)
    );
endmodule
