// Board-side parallel signals correspond to SW6 and DS6 through DS3.
// All configuration signals and step must be synchronous to the PL clock.
module vpk180_gpio (
    input wire clk, begin_load, cfg_valid, cfg_bit, cfg_commit, step,
    input wire GPIO_DIP_SW0, GPIO_DIP_SW1, GPIO_DIP_SW2, GPIO_DIP_SW3,
    output wire GPIO_LED_0_LS, GPIO_LED_1_LS, GPIO_LED_2_LS, GPIO_LED_3_LS,
    output wire active, fault
);
    wire [3:0] switches = GPIO_DIP_SW0 | (GPIO_DIP_SW1 << 1) | (GPIO_DIP_SW2 << 2) | (GPIO_DIP_SW3 << 3);
    wire [3:0] leds;
    opennpu_fabric fabric (
        .clk(clk), .begin_load(begin_load), .cfg_valid(cfg_valid), .cfg_bit(cfg_bit),
        .cfg_commit(cfg_commit), .step(step), .switches(switches), .leds(leds),
        .active(active), .fault(fault)
    );
    assign GPIO_LED_0_LS = leds[0];
    assign GPIO_LED_1_LS = leds[1];
    assign GPIO_LED_2_LS = leds[2];
    assign GPIO_LED_3_LS = leds[3];
endmodule
