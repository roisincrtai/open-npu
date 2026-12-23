// One synchronous direction of an open-link pair at the digital PHY boundary.
module open_link (
    input wire clk, reset, launch,
    input wire [63:0] frame,
    input wire [3:0] lanes,
    input wire ready,
    output wire [63:0] received,
    output wire [6:0] remaining,
    output wire done
);
    wire valid;
    wire [3:0] width;
    wire [7:0] symbols;
    link_tx serializer (.clk(clk), .reset(reset), .launch(launch), .ready(ready), .frame(frame), .lanes(lanes), .width(width), .remaining(remaining), .symbols(symbols), .valid(valid));
    link_rx deserializer (.clk(clk), .reset(reset), .valid(valid), .ready(ready), .width(width), .symbols(symbols), .received(received), .done(done));
endmodule
