#include "network.hpp"

namespace fabric {
Network::Network(unsigned nodes,unsigned width,unsigned serial_lanes)
    : per_node(width),count(width*nodes),lanes(serial_lanes) {
    if (!nodes || !width || width>256 || nodes>256 || count>256 ||
        !lanes || lanes>8 || (lanes&(lanes-1))) throw std::invalid_argument("fabric geometry");
    up.resize(count); down.resize(count); inputs.resize(count);
    inbox.resize(count); arbiters.resize(count);
    for (unsigned s=0;s<count;++s) for (unsigned d=0;d<count;++d)
        if (s!=d && s/per_node==d/per_node) mesh.try_emplace({s,d});
}

bool Network::send(Frame f) {
    if (f.src>=count || f.dst>=count || f.src==f.dst)
        throw std::invalid_argument("invalid endpoint");
    if (f.src/per_node==f.dst/per_node) return mesh.at({f.src,f.dst}).offer(f);
    return up[f.src].offer(f);
}

void Network::tick(bool ready) {
    ++cycles;
    for (auto& [port,ch]:mesh) {
        if (ch.idle()) continue;
        auto& sink=inbox[port.second];
        if (auto f=ch.tick(lanes,ready && sink.size()<8)) { sink.push_back(*f); ++local; }
    }
    for (unsigned i=0;i<count;++i) {
        if (auto f=down[i].tick(lanes,ready && inbox[i].size()<8)) {
            inbox[i].push_back(*f);
            ++remote;
        }
        if (auto f=up[i].tick(lanes,inputs[i].size()<4)) inputs[i].push_back(*f);
    }
    // One crossbar transfer per source and destination per tick.
    std::vector<bool> used(count);
    for (unsigned dst=0;dst<count;++dst) {
        auto& arb=arbiters[dst];
        for (unsigned i=0;i<count;++i) {
            unsigned src=(arb.first+i)%count;
            auto& fifo=inputs[src];
            if (used[src] || fifo.empty() || fifo.front().dst!=dst) continue;
            if (!down[dst].offer(fifo.front())) { ++blocked; break; }
            fifo.pop_front();
            used[src]=true;
            arb.last=count-1; arb.winner=src; arb.grant=1;
            arb.eval(); arb.edge();
            break;
        }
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
