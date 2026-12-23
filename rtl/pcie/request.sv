// BAR-hit, aligned one-DWORD Memory Read / Write with a 3-DWORD header.
// The upstream transaction interface supplies complete packets.
module pcie_request (
    input wire valid, reset, blocked,
    input wire [31:0] dw0, dw1, dw2,
    output wire ready, read_req, write_req, legal, image,
    output wire [17:0] offset
);
    assign ready = !reset && !blocked;
    wire accept = ready && valid;
    assign read_req = accept && dw0 == 1;
    assign write_req = accept && dw0 == 32'h40000001;
    assign offset = dw2[17:0];
    assign image = offset[17];
    wire aligned = dw2[1:0] == 0;
    wire match_bar = dw2[31:18] == 14'h2000;
    wire full_word = dw1[7:0] == 15;
    assign legal = aligned && match_bar && full_word && (read_req || write_req);
endmodule
