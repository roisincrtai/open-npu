// One physical topology per rack. Each port supplies at most one decoded
// posted write per tick. A bit in readyN corresponds to one peer mailbox.
// The return mask acknowledges the selected ingress, never a blocked flit.
module rack_switch (
    input wire clk, reset,
    input wire [3:0] ports,
    input wire [4:0] chips,
    input wire [7:0] valid,
    input wire [31:0] header0, requester0, window0,
    input wire [63:0] frame0,
    input wire [15:0] ready0,
    output wire [31:0] addr0,
    output wire [63:0] out0,
    input wire [31:0] header1, requester1, window1,
    input wire [63:0] frame1,
    input wire [15:0] ready1,
    output wire [31:0] addr1,
    output wire [63:0] out1,
    input wire [31:0] header2, requester2, window2,
    input wire [63:0] frame2,
    input wire [15:0] ready2,
    output wire [31:0] addr2,
    output wire [63:0] out2,
    input wire [31:0] header3, requester3, window3,
    input wire [63:0] frame3,
    input wire [15:0] ready3,
    output wire [31:0] addr3,
    output wire [63:0] out3,
    input wire [31:0] header4, requester4, window4,
    input wire [63:0] frame4,
    input wire [15:0] ready4,
    output wire [31:0] addr4,
    output wire [63:0] out4,
    input wire [31:0] header5, requester5, window5,
    input wire [63:0] frame5,
    input wire [15:0] ready5,
    output wire [31:0] addr5,
    output wire [63:0] out5,
    input wire [31:0] header6, requester6, window6,
    input wire [63:0] frame6,
    input wire [15:0] ready6,
    output wire [31:0] addr6,
    output wire [63:0] out6,
    input wire [31:0] header7, requester7, window7,
    input wire [63:0] frame7,
    input wire [15:0] ready7,
    output wire [31:0] addr7,
    output wire [63:0] out7,
    output wire [7:0] accepted, rejected, stalled, delivered
);
    wire [2:0] port0 = 0;
    wire v0 = valid[0] && !reset;
    wire f0, bad0;
    wire [2:0] dst0;
    wire [31:0] a0;
    wire [63:0] d0;
    pcie_ntb ingress0 (
        .valid(v0), .ports(ports), .chips(chips), .ingress(port0),
        .dw0(header0), .dw1(requester0), .dw2(window0), .payload(frame0),
        .forward(f0), .rejected(bad0), .egress(dst0), .translated(a0), .data(d0)
    );
    wire [2:0] port1 = 1;
    wire v1 = valid[1] && !reset;
    wire f1, bad1;
    wire [2:0] dst1;
    wire [31:0] a1;
    wire [63:0] d1;
    pcie_ntb ingress1 (
        .valid(v1), .ports(ports), .chips(chips), .ingress(port1),
        .dw0(header1), .dw1(requester1), .dw2(window1), .payload(frame1),
        .forward(f1), .rejected(bad1), .egress(dst1), .translated(a1), .data(d1)
    );
    wire [2:0] port2 = 2;
    wire v2 = valid[2] && !reset;
    wire f2, bad2;
    wire [2:0] dst2;
    wire [31:0] a2;
    wire [63:0] d2;
    pcie_ntb ingress2 (
        .valid(v2), .ports(ports), .chips(chips), .ingress(port2),
        .dw0(header2), .dw1(requester2), .dw2(window2), .payload(frame2),
        .forward(f2), .rejected(bad2), .egress(dst2), .translated(a2), .data(d2)
    );
    wire [2:0] port3 = 3;
    wire v3 = valid[3] && !reset;
    wire f3, bad3;
    wire [2:0] dst3;
    wire [31:0] a3;
    wire [63:0] d3;
    pcie_ntb ingress3 (
        .valid(v3), .ports(ports), .chips(chips), .ingress(port3),
        .dw0(header3), .dw1(requester3), .dw2(window3), .payload(frame3),
        .forward(f3), .rejected(bad3), .egress(dst3), .translated(a3), .data(d3)
    );
    wire [2:0] port4 = 4;
    wire v4 = valid[4] && !reset;
    wire f4, bad4;
    wire [2:0] dst4;
    wire [31:0] a4;
    wire [63:0] d4;
    pcie_ntb ingress4 (
        .valid(v4), .ports(ports), .chips(chips), .ingress(port4),
        .dw0(header4), .dw1(requester4), .dw2(window4), .payload(frame4),
        .forward(f4), .rejected(bad4), .egress(dst4), .translated(a4), .data(d4)
    );
    wire [2:0] port5 = 5;
    wire v5 = valid[5] && !reset;
    wire f5, bad5;
    wire [2:0] dst5;
    wire [31:0] a5;
    wire [63:0] d5;
    pcie_ntb ingress5 (
        .valid(v5), .ports(ports), .chips(chips), .ingress(port5),
        .dw0(header5), .dw1(requester5), .dw2(window5), .payload(frame5),
        .forward(f5), .rejected(bad5), .egress(dst5), .translated(a5), .data(d5)
    );
    wire [2:0] port6 = 6;
    wire v6 = valid[6] && !reset;
    wire f6, bad6;
    wire [2:0] dst6;
    wire [31:0] a6;
    wire [63:0] d6;
    pcie_ntb ingress6 (
        .valid(v6), .ports(ports), .chips(chips), .ingress(port6),
        .dw0(header6), .dw1(requester6), .dw2(window6), .payload(frame6),
        .forward(f6), .rejected(bad6), .egress(dst6), .translated(a6), .data(d6)
    );
    wire [2:0] port7 = 7;
    wire v7 = valid[7] && !reset;
    wire f7, bad7;
    wire [2:0] dst7;
    wire [31:0] a7;
    wire [63:0] d7;
    pcie_ntb ingress7 (
        .valid(v7), .ports(ports), .chips(chips), .ingress(port7),
        .dw0(header7), .dw1(requester7), .dw2(window7), .payload(frame7),
        .forward(f7), .rejected(bad7), .egress(dst7), .translated(a7), .data(d7)
    );
    // Egress 0 has its own pointer and can transfer concurrently with all others.
    wire [7:0] req0 = ((f0 && dst0 == 0) << 0) | ((f1 && dst1 == 0) << 1) | ((f2 && dst2 == 0) << 2) | ((f3 && dst3 == 0) << 3) | ((f4 && dst4 == 0) << 4) | ((f5 && dst5 == 0) << 5) | ((f6 && dst6 == 0) << 6) | ((f7 && dst7 == 0) << 7);
    wire [2:0] winner0;
    wire go0, enabled0;
    rack_arbiter egress0 (
        .clk(clk), .reset(reset), .ready(enabled0), .requests(req0),
        .d0(d0), .d1(d1), .d2(d2), .d3(d3), .d4(d4), .d5(d5), .d6(d6), .d7(d7),
        .a0(a0), .a1(a1), .a2(a2), .a3(a3), .a4(a4), .a5(a5), .a6(a6), .a7(a7),
        .data(out0), .address(addr0), .winner(winner0), .transfer(go0)
    );
    assign enabled0 = (ready0 >> addr0[15:12]) & 1;
    wire [7:0] ack0 = go0 ? 1 << winner0 : 0;
    // Egress 1 has its own pointer and can transfer concurrently with all others.
    wire [7:0] req1 = ((f0 && dst0 == 1) << 0) | ((f1 && dst1 == 1) << 1) | ((f2 && dst2 == 1) << 2) | ((f3 && dst3 == 1) << 3) | ((f4 && dst4 == 1) << 4) | ((f5 && dst5 == 1) << 5) | ((f6 && dst6 == 1) << 6) | ((f7 && dst7 == 1) << 7);
    wire [2:0] winner1;
    wire go1, enabled1;
    rack_arbiter egress1 (
        .clk(clk), .reset(reset), .ready(enabled1), .requests(req1),
        .d0(d0), .d1(d1), .d2(d2), .d3(d3), .d4(d4), .d5(d5), .d6(d6), .d7(d7),
        .a0(a0), .a1(a1), .a2(a2), .a3(a3), .a4(a4), .a5(a5), .a6(a6), .a7(a7),
        .data(out1), .address(addr1), .winner(winner1), .transfer(go1)
    );
    assign enabled1 = (ready1 >> addr1[15:12]) & 1;
    wire [7:0] ack1 = go1 ? 1 << winner1 : 0;
    // Egress 2 has its own pointer and can transfer concurrently with all others.
    wire [7:0] req2 = ((f0 && dst0 == 2) << 0) | ((f1 && dst1 == 2) << 1) | ((f2 && dst2 == 2) << 2) | ((f3 && dst3 == 2) << 3) | ((f4 && dst4 == 2) << 4) | ((f5 && dst5 == 2) << 5) | ((f6 && dst6 == 2) << 6) | ((f7 && dst7 == 2) << 7);
    wire [2:0] winner2;
    wire go2, enabled2;
    rack_arbiter egress2 (
        .clk(clk), .reset(reset), .ready(enabled2), .requests(req2),
        .d0(d0), .d1(d1), .d2(d2), .d3(d3), .d4(d4), .d5(d5), .d6(d6), .d7(d7),
        .a0(a0), .a1(a1), .a2(a2), .a3(a3), .a4(a4), .a5(a5), .a6(a6), .a7(a7),
        .data(out2), .address(addr2), .winner(winner2), .transfer(go2)
    );
    assign enabled2 = (ready2 >> addr2[15:12]) & 1;
    wire [7:0] ack2 = go2 ? 1 << winner2 : 0;
    // Egress 3 has its own pointer and can transfer concurrently with all others.
    wire [7:0] req3 = ((f0 && dst0 == 3) << 0) | ((f1 && dst1 == 3) << 1) | ((f2 && dst2 == 3) << 2) | ((f3 && dst3 == 3) << 3) | ((f4 && dst4 == 3) << 4) | ((f5 && dst5 == 3) << 5) | ((f6 && dst6 == 3) << 6) | ((f7 && dst7 == 3) << 7);
    wire [2:0] winner3;
    wire go3, enabled3;
    rack_arbiter egress3 (
        .clk(clk), .reset(reset), .ready(enabled3), .requests(req3),
        .d0(d0), .d1(d1), .d2(d2), .d3(d3), .d4(d4), .d5(d5), .d6(d6), .d7(d7),
        .a0(a0), .a1(a1), .a2(a2), .a3(a3), .a4(a4), .a5(a5), .a6(a6), .a7(a7),
        .data(out3), .address(addr3), .winner(winner3), .transfer(go3)
    );
    assign enabled3 = (ready3 >> addr3[15:12]) & 1;
    wire [7:0] ack3 = go3 ? 1 << winner3 : 0;
    // Egress 4 has its own pointer and can transfer concurrently with all others.
    wire [7:0] req4 = ((f0 && dst0 == 4) << 0) | ((f1 && dst1 == 4) << 1) | ((f2 && dst2 == 4) << 2) | ((f3 && dst3 == 4) << 3) | ((f4 && dst4 == 4) << 4) | ((f5 && dst5 == 4) << 5) | ((f6 && dst6 == 4) << 6) | ((f7 && dst7 == 4) << 7);
    wire [2:0] winner4;
    wire go4, enabled4;
    rack_arbiter egress4 (
        .clk(clk), .reset(reset), .ready(enabled4), .requests(req4),
        .d0(d0), .d1(d1), .d2(d2), .d3(d3), .d4(d4), .d5(d5), .d6(d6), .d7(d7),
        .a0(a0), .a1(a1), .a2(a2), .a3(a3), .a4(a4), .a5(a5), .a6(a6), .a7(a7),
        .data(out4), .address(addr4), .winner(winner4), .transfer(go4)
    );
    assign enabled4 = (ready4 >> addr4[15:12]) & 1;
    wire [7:0] ack4 = go4 ? 1 << winner4 : 0;
    // Egress 5 has its own pointer and can transfer concurrently with all others.
    wire [7:0] req5 = ((f0 && dst0 == 5) << 0) | ((f1 && dst1 == 5) << 1) | ((f2 && dst2 == 5) << 2) | ((f3 && dst3 == 5) << 3) | ((f4 && dst4 == 5) << 4) | ((f5 && dst5 == 5) << 5) | ((f6 && dst6 == 5) << 6) | ((f7 && dst7 == 5) << 7);
    wire [2:0] winner5;
    wire go5, enabled5;
    rack_arbiter egress5 (
        .clk(clk), .reset(reset), .ready(enabled5), .requests(req5),
        .d0(d0), .d1(d1), .d2(d2), .d3(d3), .d4(d4), .d5(d5), .d6(d6), .d7(d7),
        .a0(a0), .a1(a1), .a2(a2), .a3(a3), .a4(a4), .a5(a5), .a6(a6), .a7(a7),
        .data(out5), .address(addr5), .winner(winner5), .transfer(go5)
    );
    assign enabled5 = (ready5 >> addr5[15:12]) & 1;
    wire [7:0] ack5 = go5 ? 1 << winner5 : 0;
    // Egress 6 has its own pointer and can transfer concurrently with all others.
    wire [7:0] req6 = ((f0 && dst0 == 6) << 0) | ((f1 && dst1 == 6) << 1) | ((f2 && dst2 == 6) << 2) | ((f3 && dst3 == 6) << 3) | ((f4 && dst4 == 6) << 4) | ((f5 && dst5 == 6) << 5) | ((f6 && dst6 == 6) << 6) | ((f7 && dst7 == 6) << 7);
    wire [2:0] winner6;
    wire go6, enabled6;
    rack_arbiter egress6 (
        .clk(clk), .reset(reset), .ready(enabled6), .requests(req6),
        .d0(d0), .d1(d1), .d2(d2), .d3(d3), .d4(d4), .d5(d5), .d6(d6), .d7(d7),
        .a0(a0), .a1(a1), .a2(a2), .a3(a3), .a4(a4), .a5(a5), .a6(a6), .a7(a7),
        .data(out6), .address(addr6), .winner(winner6), .transfer(go6)
    );
    assign enabled6 = (ready6 >> addr6[15:12]) & 1;
    wire [7:0] ack6 = go6 ? 1 << winner6 : 0;
    // Egress 7 has its own pointer and can transfer concurrently with all others.
    wire [7:0] req7 = ((f0 && dst0 == 7) << 0) | ((f1 && dst1 == 7) << 1) | ((f2 && dst2 == 7) << 2) | ((f3 && dst3 == 7) << 3) | ((f4 && dst4 == 7) << 4) | ((f5 && dst5 == 7) << 5) | ((f6 && dst6 == 7) << 6) | ((f7 && dst7 == 7) << 7);
    wire [2:0] winner7;
    wire go7, enabled7;
    rack_arbiter egress7 (
        .clk(clk), .reset(reset), .ready(enabled7), .requests(req7),
        .d0(d0), .d1(d1), .d2(d2), .d3(d3), .d4(d4), .d5(d5), .d6(d6), .d7(d7),
        .a0(a0), .a1(a1), .a2(a2), .a3(a3), .a4(a4), .a5(a5), .a6(a6), .a7(a7),
        .data(out7), .address(addr7), .winner(winner7), .transfer(go7)
    );
    assign enabled7 = (ready7 >> addr7[15:12]) & 1;
    wire [7:0] ack7 = go7 ? 1 << winner7 : 0;
    assign accepted = ack0 | ack1 | ack2 | ack3 | ack4 | ack5 | ack6 | ack7;
    assign rejected = (bad0 << 0) | (bad1 << 1) | (bad2 << 2) | (bad3 << 3) | (bad4 << 4) | (bad5 << 5) | (bad6 << 6) | (bad7 << 7);
    assign delivered = (go0 << 0) | (go1 << 1) | (go2 << 2) | (go3 << 3) | (go4 << 4) | (go5 << 5) | (go6 << 6) | (go7 << 7);
    assign stalled = ((req0 != 0 && !go0) << 0) | ((req1 != 0 && !go1) << 1) | ((req2 != 0 && !go2) << 2) | ((req3 != 0 && !go3) << 3) | ((req4 != 0 && !go4) << 4) | ((req5 != 0 && !go5) << 5) | ((req6 != 0 && !go6) << 6) | ((req7 != 0 && !go7) << 7);
endmodule
