#pragma once
#include "netlist.hpp"
#include <istream>

namespace fpga {
struct Fabric {
    unsigned rows, lanes, inputs, registers, outputs, k;
    unsigned banks=0, address=0, width=0;
    unsigned tracks() const {return lanes+inputs+registers+banks*width;}
    unsigned port_count() const {return 2+2*address+width;}
    unsigned destinations() const {return registers+outputs+banks*port_count();}
    unsigned select_bits() const;
    size_t bits() const;
    static Fabric read(std::istream&);
};
struct Site {
    unsigned net;
    bool relay;
    Bits pins;
    uint64_t truth;
};
struct Layout {
    Fabric fabric;
    std::vector<std::vector<Site>> rows;
    Bits sinks;
    string placement() const;
};
struct Route {
    Fabric fabric;
    std::vector<std::vector<Site>> rows;
    Bits sinks;
    string report() const;
    std::vector<uint8_t> encode() const;
    void verify(const Netlist&) const;
};
Layout place(const Netlist&,Fabric);
Route route(const Netlist&,const Layout&);
string emit_fabric(Fabric);
Netlist decode(Fabric,std::istream&);
}
