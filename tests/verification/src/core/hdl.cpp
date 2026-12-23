#include "module.hpp"
#include <fstream>
#include <cassert>
#include <iostream>
int main() {
    auto compile=[](std::string text){
        std::ofstream("build/input.sv")<<text;
        return hdl::Module("build/input.sv").emit();
    };
    for(std::string value:{"missing","x[8]","x @ 2","8'd256"}) {
        try {
            compile("module bad (\ninput wire [7:0] x,\noutput wire y\n);\nassign y = "+value+";\nendmodule\n");
            assert(false);
        } catch(const std::exception& e){assert(std::string(e.what()).find("input.sv:5:")!=std::string::npos);}
    }
    auto out=compile("module example(input [7:0] a,b, output [7:0] y); assign y=(a+b)^8'b10101010; endmodule");
    assert(out.find("struct example")!=std::string::npos && out.find("170u")!=std::string::npos);
    compile("module x(input wire a,output wire y); assign y=a; endmodule");
    compile("module group(input wire a,output y); wire first, second;\n"
            "x stage (\n.a(a),\n.y(first)\n);\nassign second=first; assign y=second; endmodule");
    try {compile("module top(input [7:0] a,output y); x cell0 (.a(a), .y(y)); endmodule");assert(false);}
    catch(const std::exception& e){assert(std::string(e.what()).find("width mismatch")!=std::string::npos);}
    for(std::string bad:{"`UNDEFINED", "`define 2bad", "`define BAD \\"}) {
        try {compile(bad);assert(false);}
        catch(const std::exception& e){assert(std::string(e.what()).find("macro")!=std::string::npos);}
    }
    compile("module defs(input wire a,output wire y); assign y=a; endmodule\n"
            "`define CONNECT \\\n wire t = a; \\\n assign y = t;\n");
    auto expanded=compile("module expanded(input wire a,output wire y);\n`CONNECT\nendmodule");
    assert(expanded.find("struct expanded")!=std::string::npos);
    std::cout<<"PASS Verilog compiler diagnostics and external ANSI syntax\n";
}
