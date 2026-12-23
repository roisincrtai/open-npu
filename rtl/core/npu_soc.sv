// Programmable device. Queue and host memory are external read ports.
module npu_soc (
    input wire clk,
    input wire reset,
    input wire ready, bram,
    input wire [31:0] count,
    input wire [31:0] op,
    input wire [31:0] dst,
    input wire [31:0] a,
    input wire [31:0] b,
    input wire [31:0] m,
    input wire [31:0] n,
    input wire [31:0] k,
    input wire [4:0] scale,
    input wire [7:0] host_byte,
    output wire [31:0] pc,
    output wire trap,
    output wire busy,
    output wire done,
    output wire launch,
    output wire finished,
    output wire [31:0] index,
    output wire [31:0] host_addr,
    output wire store_host,
    output wire read_host,
    output wire [7:0] byte_out,
    output wire mac_step,
    output wire [3:0] state
);
    wire [31:0] address;
    wire [31:0] wdata;
    wire [3:0] strobes;
    wire reading;
    wire [31:0] rdata = !busy;
    wire [31:0] code;
    monitor_rom firmware (.pc(pc), .code(code));
    wire cpu_ready = 1;
    wire cpu_trap;
    rv32 processor (
        .clk(clk), .reset(reset), .ready(cpu_ready), .insn(code),
        .rdata(rdata), .pc(pc), .address(address), .wdata(wdata),
        .strobes(strobes), .reading(reading), .trap(cpu_trap)
    );
    wire doorbell = strobes == 15 && address == 0;

    queue_control queue_unit (
        .clk(clk), .reset(reset), .doorbell(doorbell), .done(done),
        .count(count), .index(index), .busy(busy), .launch(launch),
        .finished(finished)
    );
    wire [31:0] read_addr;
    wire [31:0] write_addr;
    wire write_byte;
    wire write_word;
    wire clear;
    wire load_a;
    wire load_b;
    wire padded;
    wire capture;
    wire [5:0] lane;
    // The three engines share the descriptor head and scratchpad exclusively.
    wire is_dot = op == 6;
    wire is_wide = op == 9;
    wire wide_start = launch && is_wide;
    wire tensor_start = launch && !is_dot && !is_wide;
    wire dot_start = launch && is_dot;
    wire [31:0] word_out;
    wire advance;
    wire [31:0] dot_read, dot_write, dot_data;
    wire [2:0] phase;
    wire dot_put, dot_step, dot_done, dot_fault;
    packed_dot packed_unit (
        .clk(clk), .reset(reset), .start(dot_start), .ready(advance),
        .a(a), .b(b), .dst(dst), .length(m),
        .word_in(word_out), .read_addr(dot_read), .write_addr(dot_write), .word_out(dot_data),
        .write_en(dot_put), .step(dot_step), .done(dot_done), .fault(dot_fault),
        .phase(phase)
    );
    wire [31:0] wide_read, wide_write, wide_data;
    wire [2:0] wide_phase;
    wire [2:0] fmt = n[2:0];
    wire wide_put, wide_step, wide_done;
    wide_dot mixed_precision (
        .clk(clk), .reset(reset), .start(wide_start), .ready(advance),
        .a(a), .b(b), .dst(dst), .length(m), .fmt(fmt),
        .word_in(word_out), .read_addr(wide_read), .write_addr(wide_write), .word_out(wide_data),
        .write_en(wide_put), .step(wide_step), .done(wide_done), .phase(wide_phase)
    );
    wire tensor_done, tensor_step;
    wire [3:0] tensor_state;
    sequencer dispatch (
        .clk(clk), .reset(reset), .launch(tensor_start), .ready(advance),
        .op(op), .dst(dst), .a(a), .b(b),
        .m(m), .n(n), .k(k), .done(tensor_done),
        .state(tensor_state), .host_addr(host_addr), .read_addr(read_addr), .write_addr(write_addr),
        .store_host(store_host), .write_byte(write_byte), .write_word(write_word), .clear(clear),
        .load_a(load_a), .load_b(load_b), .padded(padded), .mac_step(tensor_step),
        .capture(capture), .lane(lane)
    );
    assign trap = cpu_trap || dot_fault;
    assign done = is_wide ? wide_done : is_dot ? dot_done : tensor_done;
    assign mac_step = is_wide ? wide_step : is_dot ? dot_step : tensor_step;
    assign state = is_wide ? 8 + wide_phase : is_dot ? 8 + phase : tensor_state;
    wire [16:0] raddr = is_wide ? wide_read[16:0] : is_dot ? dot_read[16:0] : read_addr[16:0];
    wire [16:0] waddr = is_wide ? wide_write[16:0] : is_dot ? dot_write[16:0] : write_addr[16:0];
    wire put_word = is_wide ? wide_put : is_dot ? dot_put : write_word;
    wire [31:0] value;
    // The FPGA tops tie bram high. An operand is consumed only after
    // synchronous RAM has returned it. HOLD covers external backpressure.
    wire tensor_read = (tensor_state == 1 && op == 2) || tensor_state == 3 || tensor_state >= 6;
    wire need = is_dot ? (phase == 1 || phase == 2) : is_wide ? (wide_phase >= 1 && wide_phase <= 4) : tensor_read;
    wire fetch = bram && need;
    wire valid;
    assign advance = ready && (!fetch || valid);
    wire [31:0] ram_word, direct_word;
    wire [7:0] ram_byte, direct_byte;
    wire sync_word = bram && put_word;
    wire sync_byte = bram && write_byte;
    wire async_word = !bram && put_word;
    wire async_byte = !bram && write_byte;
    scratch_bram block_ram (
        .clk(clk), .reset(reset), .request(fetch), .accept(advance),
        .raddr(raddr), .waddr(waddr), .value(value),
        .put_word(sync_word), .put_byte(sync_byte), .valid(valid),
        .word_out(ram_word), .byte_out(ram_byte)
    );
    assign word_out = bram ? ram_word : direct_word;
    assign byte_out = bram ? ram_byte : direct_byte;
    scratch local_ram (
        .clk(clk), .raddr(raddr), .waddr(waddr), .value(value),
        .put_word(async_word), .put_byte(async_byte), .word_out(direct_word), .byte_out(direct_byte)
    );
    wire [7:0] data = padded ? 0 : byte_out;
    wire [2:0] column = lane[2:0];
    wire row0 = load_a && column == 0;
    wire [31:0] sum0;
    array_row bank0 (
        .clk(clk), .clear(clear), .accept_a(row0), .load_b(load_b),
        .column(column), .step(tensor_step), .data(data), .result(sum0)
    );
    wire row1 = load_a && column == 1;
    wire [31:0] sum1;
    array_row bank1 (
        .clk(clk), .clear(clear), .accept_a(row1), .load_b(load_b),
        .column(column), .step(tensor_step), .data(data), .result(sum1)
    );
    wire row2 = load_a && column == 2;
    wire [31:0] sum2;
    array_row bank2 (
        .clk(clk), .clear(clear), .accept_a(row2), .load_b(load_b),
        .column(column), .step(tensor_step), .data(data), .result(sum2)
    );
    wire row3 = load_a && column == 3;
    wire [31:0] sum3;
    array_row bank3 (
        .clk(clk), .clear(clear), .accept_a(row3), .load_b(load_b),
        .column(column), .step(tensor_step), .data(data), .result(sum3)
    );
    wire row4 = load_a && column == 4;
    wire [31:0] sum4;
    array_row bank4 (
        .clk(clk), .clear(clear), .accept_a(row4), .load_b(load_b),
        .column(column), .step(tensor_step), .data(data), .result(sum4)
    );
    wire row5 = load_a && column == 5;
    wire [31:0] sum5;
    array_row bank5 (
        .clk(clk), .clear(clear), .accept_a(row5), .load_b(load_b),
        .column(column), .step(tensor_step), .data(data), .result(sum5)
    );
    wire row6 = load_a && column == 6;
    wire [31:0] sum6;
    array_row bank6 (
        .clk(clk), .clear(clear), .accept_a(row6), .load_b(load_b),
        .column(column), .step(tensor_step), .data(data), .result(sum6)
    );
    wire row7 = load_a && column == 7;
    wire [31:0] sum7;
    array_row bank7 (
        .clk(clk), .clear(clear), .accept_a(row7), .load_b(load_b),
        .column(column), .step(tensor_step), .data(data), .result(sum7)
    );
    wire [31:0] dot = lane[5:3] == 0 ? sum0 : lane[5:3] == 1 ? sum1 : lane[5:3] == 2 ? sum2 : lane[5:3] == 3 ? sum3 : lane[5:3] == 4 ? sum4 : lane[5:3] == 5 ? sum5 : lane[5:3] == 6 ? sum6 : sum7;
    wire [31:0] sum;
    wire [7:0] scaled;
    vector_lane addition (.clk(clk), .capture(capture), .data(word_out), .sum(sum));
    requant cast_unit (.value(word_out), .shift(scale), .result(scaled));
    assign value = is_wide ? wide_data : is_dot ? dot_data : op == 1 ? host_byte : op == 3 ? dot : op == 4 ? sum : scaled;
    assign read_host = write_byte && op == 1;
endmodule
