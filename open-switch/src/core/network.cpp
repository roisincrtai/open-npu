#include "network.hpp"

namespace fabric {
Network::Network(unsigned nodes,unsigned width,unsigned serial_lanes)
    : per_node(width),count(width*nodes),lanes(serial_lanes) {
    if (!nodes || !width || width>16 || nodes>8 ||
        !lanes || lanes>8 || (lanes&(lanes-1))) throw std::invalid_argument("fabric geometry");
    inputs.resize(count); inbox.resize(count);
    ingress.resize(nodes); egress.resize(nodes);
    for (unsigned s=0;s<count;++s) for (unsigned d=0;d<count;++d)
        if (s!=d && s/per_node==d/per_node) mesh.try_emplace({s,d});
}

bool Network::send(Frame f) {
    if (f.src>=count || f.dst>=count || f.src==f.dst)
        throw std::invalid_argument("invalid endpoint");
    if (f.src/per_node==f.dst/per_node) return mesh.at({f.src,f.dst}).offer(f);
    if(inputs[f.src].size()==4) return false;
    inputs[f.src].push_back(f);
    return true;
}

void Network::tick(bool ready) {
    ++cycles;
    for (auto& [port,ch]:mesh) {
        if (ch.idle()) continue;
        auto& sink=inbox[port.second];
        if (auto f=ch.tick(lanes,ready && sink.size()<8)) { sink.push_back(*f); ++local; }
    }
    // Each root presents at most one write to the single rack switch.
    std::array<pcie_ntb,8> writes{};
    for(auto& output:egress) output.requests=0;
    for(unsigned root=0;root<ingress.size();++root) {
        auto& a=ingress[root];
        for(unsigned offset=0;offset<per_node;++offset) {
            unsigned slot=(a.first+offset)%per_node;
            auto& fifo=inputs[root*per_node+slot];
            if(fifo.empty()) continue;
            auto& w=writes[root];
            w=posted_write(fifo.front(),ingress.size(),per_node);
            if(!w.forward) throw std::runtime_error("rejected PCIe peer write");
            egress[w.egress].requests|=1u<<root;
            a.winner=slot;
            break;
        }
    }
    for(unsigned port=0;port<egress.size();++port) {
        auto& output=egress[port];
        if(!output.requests) continue;
        output.d0=writes[0].data; output.a0=writes[0].translated;
        output.d1=writes[1].data; output.a1=writes[1].translated;
        output.d2=writes[2].data; output.a2=writes[2].translated;
        output.d3=writes[3].data; output.a3=writes[3].translated;
        output.d4=writes[4].data; output.a4=writes[4].translated;
        output.d5=writes[5].data; output.a5=writes[5].translated;
        output.d6=writes[6].data; output.a6=writes[6].translated;
        output.d7=writes[7].data; output.a7=writes[7].translated;
        output.ready=0;
        output.eval();
        auto src=output.winner;
        auto& sink=inbox.at(port*per_node+((output.address>>12)&15));
        output.ready=ready && sink.size()<8;
        output.eval();
        if(!output.transfer) {++blocked;continue;}
        sink.push_back(Frame::unpack(output.data));
        auto& a=ingress[src];
        inputs[src*per_node+a.winner].pop_front();
        a.grant=1; a.last=per_node-1;
        a.eval(); a.edge();
        output.edge();
        ++remote;
    }
}

std::optional<Frame> Network::receive(unsigned dst) {
    auto& q=inbox.at(dst);
    if (q.empty()) return {};
    auto f=q.front();
    q.pop_front();
    return f;
}
}
