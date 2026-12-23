// One instruction per accepted transaction. Word-aligned data return with byte enables.
module rv32 (
    input wire clk,
    input wire reset,
    input wire ready,
    input wire [31:0] insn,
    input wire [31:0] rdata,
    output logic [31:0] pc,
    output wire [31:0] address,
    output wire [31:0] wdata,
    output wire [3:0] strobes,
    output wire reading,
    output wire trap
);
    logic [31:0] regs [0:31];
    logic [31:0] mtvec;
    logic [31:0] mepc;
    logic [31:0] mcause;
    logic [31:0] scratch;
    wire [6:0] op = insn[6:0];
    wire [2:0] f = insn[14:12];
    wire [6:0] fn = insn[31:25];
    wire [4:0] rd = insn[11:7];
    wire [4:0] rs1 = insn[19:15];
    wire [4:0] rs2 = insn[24:20];
    wire [31:0] a = rs1 == 0 ? 0 : regs[rs1];
    wire [31:0] src = rs2 == 0 ? 0 : regs[rs2];
    wire [31:0] iimm = (insn[31:20] ^ 2048) - 2048;
    wire [31:0] simm = (iimm & 32'hffffffe0) | rd;
    wire [31:0] upper = insn & 32'hfffff000;
    wire [31:0] branch_imm = ((0 - insn[31]) << 12) | (insn[7] << 11) | (insn[30:25] << 5) | (insn[11:8] << 1);
    wire [31:0] jump_imm = ((0 - insn[31]) << 20) | (insn & 32'hff000) | (insn[20] << 11) | (insn[30:21] << 1);
    wire [31:0] b = op == 19 ? iimm : src;
    wire [4:0] sh = b[4:0];
    wire less = (a ^ 32'h80000000) < (b ^ 32'h80000000);
    wire [31:0] shifted = insn[30] && a[31] ? ~(~a >> sh) : a >> sh;
    wire [31:0] alu = f == 0 ? (op == 51 && insn[30] ? a - b : a + b) : f == 1 ? a << sh : f == 2 ? less : f == 3 ? a < b : f == 4 ? a ^ b : f == 5 ? shifted : f == 6 ? a | b : a & b;
    wire neg_a = a[31] && (f == 1 || f == 2 || f == 4 || f == 6);
    wire neg_b = b[31] && (f == 1 || f == 4 || f == 6);
    wire [31:0] ax = neg_a ? 0 - a : a;
    wire [31:0] bx = neg_b ? 0 - b : b;
    wire [63:0] product = (64'd0 + ax) * bx;
    wire [63:0] signed_product = neg_a != neg_b ? 64'd0 - product : product;
    wire [31:0] quotient = bx == 0 ? 0 : ax / bx;
    wire [31:0] remainder = bx == 0 ? ax : ax % bx;
    wire [31:0] muldiv = f == 0 ? product[31:0] : f < 4 ? signed_product[63:32] : f < 6 ? (bx == 0 ? 32'hffffffff : neg_a != neg_b ? 0 - quotient : quotient) : neg_a ? 0 - remainder : remainder;
    wire branch_taken = f == 0 ? a == b : f == 1 ? a != b : f == 4 ? less : f == 5 ? !less : f == 6 ? a < b : a >= b;
    wire mret = insn == 32'h30200073;
    wire [31:0] target = mret ? mepc : op == 111 ? pc + jump_imm : op == 103 ? (a + iimm) & 32'hfffffffe : op == 99 && branch_taken ? pc + branch_imm : pc + 4;
    assign address = a + (op == 35 ? simm : iimm);
    wire [4:0] offset_bits = address[1:0] << 3;
    wire [31:0] data = rdata >> offset_bits;
    wire [31:0] loaded = f == 0 ? (data[7:0] ^ 128) - 128 : f == 1 ? (data[15:0] ^ 32768) - 32768 : f == 4 ? data[7:0] : f == 5 ? data[15:0] : data;
    wire [11:0] csr = insn[31:20];
    wire csr_ok = csr == 32'h305 || csr == 32'h340 || csr == 32'h341 || csr == 32'h342;
    wire [31:0] old_csr = csr == 32'h305 ? mtvec : csr == 32'h341 ? mepc : csr == 32'h342 ? mcause : scratch;
    wire [31:0] operand = f[2] ? rs1 : a;
    wire [31:0] new_csr = f[1:0] == 1 ? operand : f[1:0] == 2 ? old_csr | operand : old_csr & ~operand;
    wire valid_op = op == 55 || op == 23 || op == 111 || (op == 103 && f == 0) || (op == 99 && f != 2 && f != 3);
    wire valid_mem = (op == 3 && (f < 3 || f == 4 || f == 5)) || (op == 35 && f < 3) || (op == 15 && f == 0);
    wire valid_alu = (op == 51 && (fn < 2 || (fn == 32 && (f == 0 || f == 5)))) || (op == 19 && ((f != 1 && f != 5) || fn == 0 || (fn == 32 && f == 5)));
    wire valid_csr = op == 115 && f[1:0] != 0 && csr_ok;
    wire misalign = (op == 3 || op == 35) && ((f[1:0] == 1 && address[0]) || (f == 2 && address[1:0] != 0));
    wire illegal = !(valid_op || valid_mem || valid_alu || valid_csr || mret);
    assign trap = illegal || misalign || target[1:0] != 0;
    wire [31:0] cause = insn == 115 ? 11 : insn == 32'h00100073 ? 3 : illegal ? 2 : misalign ? (op == 3 ? 4 : 6) : 0;
    assign reading = op == 3 && !trap && !reset;
    assign strobes = op == 35 && !trap && !reset ? (f == 0 ? 1 : f == 1 ? 3 : 15) << address[1:0] : 0;
    assign wdata = src << offset_bits;
    wire [31:0] result = op == 55 ? upper : op == 23 ? pc + upper : op == 111 || op == 103 ? pc + 4 : op == 3 ? loaded : op == 115 ? old_csr : op == 51 && fn == 1 ? muldiv : alu;
    wire retire = ready && !reset && !trap;
    always_ff @(posedge clk) begin
        if (retire && rd != 0 && op != 99 && op != 35 && op != 15 && !mret) regs[rd] <= result;
        if (ready) pc <= trap ? mtvec : target;
        if (retire && valid_csr && csr == 32'h340) scratch <= new_csr;
        if (retire && valid_csr && csr == 32'h305) mtvec <= new_csr & 32'hfffffffc;
        if (retire && valid_csr && csr == 32'h341) mepc <= new_csr & 32'hfffffffc;
        if (retire && valid_csr && csr == 32'h342) mcause <= new_csr;
        if (ready && trap) mepc <= pc;
        if (ready && trap) mcause <= cause;
        if (reset) pc <= 0;
        if (reset) mtvec <= 0;
        if (reset) mepc <= 0;
        if (reset) mcause <= 0;
        if (reset) scratch <= 0;
    end
endmodule
