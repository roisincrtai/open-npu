// Deliberately small RV32I assembler for the management ROM.
#include <cstdint>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <vector>

static unsigned reg(std::istream &in) {
    char x; unsigned n;
    if (!(in>>x>>n) || x!='x' || n>31) throw std::invalid_argument("expected register");
    return n;
}
static uint32_t offset(std::istream &in,int limit,int align) {
    int n;
    if (!(in>>n) || n < -limit || n>=limit || n%align)
        throw std::invalid_argument("invalid immediate");
    return n;
}
int main() try {
    std::vector<uint32_t> rom;
    for (std::string line;std::getline(std::cin,line);) {
        line=line.substr(0,line.find('#'));
        for(char& c:line) if(c==',' || c=='(' || c==')') c=' ';
        std::istringstream input(line);
        std::string op;
        if (!(input>>op)) continue;
        unsigned r=reg(input);
        if (op=="lw" || op=="sw") {
            auto imm=offset(input,2048,1),base=reg(input);
            rom.push_back(op=="lw" ? (imm<<20)|(base<<15)|0x2003|(r<<7) :
                ((imm&0xfe0)<<20)|(r<<20)|(base<<15)|0x2023|((imm&31)<<7));
        } else if (op=="beq") {
            auto s=reg(input),d=offset(input,4096,4);
            rom.push_back(((d&4096)<<19)|((d&2048)>>4)|((d&2016)<<20)|((d&30)<<7)|(r<<15)|(s<<20)|99);
        } else if (op=="jal") {
            auto d=offset(input,1048576,4);
            rom.push_back(((d&0x100000)<<11)|(d&0xff000)|((d&2048)<<9)|((d&2046)<<20)|(r<<7)|111);
        } else throw std::invalid_argument("unknown opcode");
        if (input>>op) throw std::invalid_argument("extra operand");
    }
    if (rom.empty()) throw std::invalid_argument("empty firmware");
    std::cout<<"module monitor_rom(input wire [31:0] pc, output wire [31:0] code);\nassign code = ";
    for(size_t i=0;i<rom.size();++i)
        std::cout<<"pc == "<<std::dec<<4*i<<" ? 32'h"<<std::hex<<rom[i]<<" : ";
    std::cout<<"0;\nendmodule\n";
} catch(const std::exception& e) { std::cerr<<e.what()<<'\n'; return 1; }
