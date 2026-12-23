// Restricted posted Memory Write at a rack-switch NTB ingress.
// Inputs are decoded DWORDs, not physical PCIe symbols. Each root owns one port.
module pcie_ntb (
    input wire valid,
    input wire [3:0] ports,
    input wire [4:0] chips,
    input wire [2:0] ingress,
    input wire [31:0] dw0, dw1, dw2,
    input wire [63:0] payload,
    output wire forward, rejected,
    output wire [2:0] egress,
    output wire [31:0] translated,
    output wire [63:0] data
);
    wire [3:0] source = dw1[22:19];
    wire [3:0] slot = dw2[15:12];
    assign egress = dw2[18:16];
    wire layout = ports >= 2 && ports <= 8 && chips > 0 && chips <= 16;
    wire peer = ingress < ports && egress < ports && ingress != egress;
    wire header_ok = dw0 == 32'h40000002 && dw1[15:0] == 255;
    wire requester = dw1[31:24] == ingress + 1 && dw1[23] == 0 && dw1[18:16] == 0 && source < chips;
    wire aperture = dw2[31:19] == 13'h1000 && slot < chips && dw2[11:0] == 0;
    wire ids = payload[63:56] == ingress * chips + source && payload[55:48] == egress * chips + slot;
    assign forward = valid && layout && peer && header_ok && requester && aperture && ids;
    assign rejected = valid && !forward;
    assign translated = forward ? 32'h90000000 | (dw2 & 32'hf000) : 0;
    assign data = forward ? payload : 0;
endmodule
