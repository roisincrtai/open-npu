// Firmware doorbell at address 0 and completion status at 4.
module queue_control (
    input wire clk,
    input wire reset,
    input wire doorbell,
    input wire done,
    input wire [31:0] count,
    output logic [31:0] index,
    output logic busy,
    output wire launch,
    output wire finished
);
    assign finished = index == count;
    assign launch = doorbell && !busy && !finished;
    always_ff @(posedge clk) begin
        if (launch) busy <= 1;
        if (done && busy) index <= index + 1;
        if (done) busy <= 0;
        if (reset) index <= 0;
        if (reset) busy <= 0;
    end
endmodule
