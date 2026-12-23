// Eight feed-forward rows and four clocked feedback paths. A complete
// configuration has 64 * 88 cell bits plus 32 destination selector bits.
// Hold begin_load for one or more rising edges before sending a new frame.
module opennpu_fabric (
    input wire clk, begin_load, cfg_valid, cfg_bit, cfg_commit, step,
    input wire [3:0] switches,
    output wire [3:0] leds,
    output logic active, fault
);
    logic [12:0] count;
    logic [31:0] outputs;
    logic [3:0] feedback;
    wire load = !begin_load && !active && !fault && cfg_valid && !cfg_commit && count < 5664;
    wire commit_ok = cfg_commit && !cfg_valid && count == 5664 && !active && !fault;
    wire bad = (cfg_valid && !load) || (cfg_commit && !commit_ok);
    wire first = outputs[31];
    wire [7:0] ground = 0;
    wire [7:0] row0;
    wire chain0;
    fabric_row fabric0 (
        .clk(clk), .load(load), .serial_in(first),
        .previous(ground), .switches(switches), .feedback(feedback),
        .serial_out(chain0), .result(row0)
    );
    wire [7:0] row1;
    wire chain1;
    fabric_row fabric1 (
        .clk(clk), .load(load), .serial_in(chain0),
        .previous(row0), .switches(switches), .feedback(feedback),
        .serial_out(chain1), .result(row1)
    );
    wire [7:0] row2;
    wire chain2;
    fabric_row fabric2 (
        .clk(clk), .load(load), .serial_in(chain1),
        .previous(row1), .switches(switches), .feedback(feedback),
        .serial_out(chain2), .result(row2)
    );
    wire [7:0] row3;
    wire chain3;
    fabric_row fabric3 (
        .clk(clk), .load(load), .serial_in(chain2),
        .previous(row2), .switches(switches), .feedback(feedback),
        .serial_out(chain3), .result(row3)
    );
    wire [7:0] row4;
    wire chain4;
    fabric_row fabric4 (
        .clk(clk), .load(load), .serial_in(chain3),
        .previous(row3), .switches(switches), .feedback(feedback),
        .serial_out(chain4), .result(row4)
    );
    wire [7:0] row5;
    wire chain5;
    fabric_row fabric5 (
        .clk(clk), .load(load), .serial_in(chain4),
        .previous(row4), .switches(switches), .feedback(feedback),
        .serial_out(chain5), .result(row5)
    );
    wire [7:0] row6;
    wire chain6;
    fabric_row fabric6 (
        .clk(clk), .load(load), .serial_in(chain5),
        .previous(row5), .switches(switches), .feedback(feedback),
        .serial_out(chain6), .result(row6)
    );
    wire [7:0] row7;
    wire chain7;
    fabric_row fabric7 (
        .clk(clk), .load(load), .serial_in(chain6),
        .previous(row6), .switches(switches), .feedback(feedback),
        .serial_out(chain7), .result(row7)
    );
    wire [15:0] tracks = row7 | (switches << 8) | (feedback << 12);
    wire d0 = tracks >> outputs[3:0];
    wire d1 = tracks >> outputs[7:4];
    wire d2 = tracks >> outputs[11:8];
    wire d3 = tracks >> outputs[15:12];
    wire d0q = tracks >> outputs[19:16];
    wire d1q = tracks >> outputs[23:20];
    wire d2q = tracks >> outputs[27:24];
    wire d3q = tracks >> outputs[31:28];
    wire [3:0] next_state = (d0 << 0) | (d1 << 1) | (d2 << 2) | (d3 << 3);
    wire [3:0] visible = (d0q << 0) | (d1q << 1) | (d2q << 2) | (d3q << 3);
    assign leds = active ? visible : 0;
    always_ff @(posedge clk) begin
        if (load) outputs <= (outputs << 1) | cfg_bit;
        if (load) count <= count + 1;
        if (active && step && !begin_load && !bad) feedback <= next_state;
        if (commit_ok) active <= 1;
        if (bad) active <= 0;
        if (bad) fault <= 1;
        if (begin_load) count <= 0;
        if (begin_load) feedback <= 0;
        if (begin_load) active <= 0;
        if (begin_load) fault <= 0;
    end
endmodule
