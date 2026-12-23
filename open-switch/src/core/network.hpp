#pragma once
#include "rack.hpp"
#include <map>
#include <vector>

namespace fabric {
class Network {
    using Port = std::pair<unsigned,unsigned>;
    unsigned per_node, count, lanes;
    std::map<Port,Channel> mesh;
    std::vector<open_switch> ingress;
    std::vector<rack_arbiter> egress;
    std::vector<std::deque<Frame>> inputs,inbox;
public:
    uint64_t cycles=0,local=0,remote=0,blocked=0;
    Network(unsigned nodes,unsigned width=16,unsigned serial_lanes=4);
    bool send(Frame frame);
    void tick(bool receive_ready=true);
    std::optional<Frame> receive(unsigned dst);
    unsigned pairs() const { return mesh.size()/2; }
};
}
