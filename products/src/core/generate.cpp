// Specialize a signed packed dot-product lane at build time.
#include <iostream>
#include <stdexcept>
#include <string>

int main(int argc,char** argv) {
    std::string type=argc==2 ? argv[1] : "";
    bool ternary=type=="1.58";
    if (!ternary && type!="1" && type!="4" && type!="8" && type!="16" && type!="32") {
        std::cerr << "precision must be 1, 1.58, 4, 8, 16 or 32\n"; return 2;
    }
    int bits=ternary ? 8 : std::stoi(type);
    int count=ternary ? 5 : 32/bits;
    std::cout << "module product (\n"
              << "    input wire clk,\n    input wire clear,\n    input wire enable,\n"
              << "    input wire [" << (ternary ? 7 : 31) << ":0] a,\n"
              << "    input wire [" << (ternary ? 7 : 31) << ":0] b,\n"
              << "    output wire invalid,\n    output logic [63:0] acc\n);\n"
              << "    assign invalid = " << (ternary ? "a >= 243 || b >= 243" : "0") << ";\n";
    unsigned divisor=1;
    for (int i=0;i<count;++i) {
        for (char arg : {'a','b'}) {
            std::cout << "    wire [63:0] " << arg << i << " = ";
            if (ternary)
                std::cout << "64'd0 + ((" << arg << " / " << divisor << ") % 3) - 1";
            else if (bits==1)
                std::cout << arg << "[" << i << "] ? 64'd1 : 64'hffffffffffffffff";
            else {
                auto sign = 1u << (bits-1);
                std::cout << "(64'd0 + (" << arg << "[" << (i+1)*bits-1 << ":" << i*bits
                          << "] ^ 32'd" << sign << ")) - 64'd" << sign;
            }
            std::cout << ";\n";
        }
        if (ternary) divisor*=3;
    }
    std::cout << "    wire [63:0] dot = a0 * b0";
    for (int i=1;i<count;++i) std::cout << " + a" << i << " * b" << i;
    std::cout << ";\n    always_ff @(posedge clk) begin\n"
              << "        if (enable && !invalid) acc <= acc + dot;\n"
              << "        if (clear) acc <= 0;\n    end\nendmodule\n";
}
