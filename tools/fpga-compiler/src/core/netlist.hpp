#pragma once
#include <algorithm>
#include <array>
#include <cstdint>
#include <functional>
#include <map>
#include <set>
#include <stdexcept>
#include <string>
#include <vector>

namespace fpga {
using std::string;
using Bits=std::vector<unsigned>;
struct Node {
    Bits pins;
    uint64_t truth=0;
    string name;
};
// One synchronous read port, one write port. The output holds on idle edges.
struct Bank {
    unsigned address, width;
    Bits q, ports; // read enable, read address, write enable, write address, data
};
struct Netlist {
    std::vector<Bank> banks;
    std::vector<Node> nodes{{{},0,"zero"},{{},~0ull,"one"}};
    unsigned arity=6;
    bool clock=false;
    Bits inputs, state, next, outputs;
    std::set<unsigned> unsupported;
    void verify_live_cones() const;
    std::vector<string> labels;
    std::map<std::pair<Bits,uint64_t>,unsigned> table;
    unsigned source(const string&);
    unsigned gate(unsigned a,unsigned b,unsigned c,unsigned mask);
    unsigned mux(unsigned sel,unsigned yes,unsigned no) {return gate(no,yes,sel,0xca);}
    unsigned inv(unsigned x) {return gate(x,0,0,0x55);}
    unsigned binary(unsigned a,unsigned b,unsigned mask) {return gate(a,b,0,mask);}
    Bits order() const;
    string dump() const;
};
Netlist synthesize(const std::vector<string>& files,const string& top,unsigned arity);
string scan(Netlist&);
string portable(const Netlist&,const string&);
using Arrays=std::map<string,unsigned>;
using Resolve=std::function<Bits(const string&)>;
Bits expression(Netlist&,const string&,unsigned width,const Resolve&,const Arrays&);
}
