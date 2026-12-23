#pragma once
#include "netlist.hpp"

namespace physical {
// Distances are switch counts measured from the decoded configuration.
// This is a single-clock, synchronous I/O budget with ideal clock distribution.
struct Timing {
    enum class Kind { ff, ram, pad };
    struct Sink { unsigned id, switches; Kind kind; std::string name; };
    std::map<unsigned,fpga::Bits> routes;
    std::vector<Sink> sinks;
    bool analyze(const fpga::Netlist&,const std::string& path) const;
};
}
