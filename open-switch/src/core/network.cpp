#include "network.hpp"

namespace fabric {
Network::Network(unsigned nodes,unsigned width,unsigned serial_lanes)
    : per_node(width),count(width*nodes),lanes(serial_lanes) {
    if (!nodes || !width || width>16 || nodes>8 ||
        !lanes || lanes>8 || (lanes&(lanes-1))) throw std::invalid_argument("fabric geometry");
    inputs.resize(count); inbox.resize(count);
    ingress.resize(nodes);
    rack.ports=nodes; rack.chips=width;
    rack.reset=1; rack.eval(); rack.edge(); rack.reset=0;
    for(auto& arb:ingress) {
        arb.chips=width;
        arb.reset=1; arb.eval(); arb.edge(); arb.reset=0;
    }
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
    if(ingress.size()==1) return;
    // Drive queue heads and mailbox space. RTL selects each source, translates
    // windows, routes the data and returns accepted and delivered masks.
    auto& sw=rack;
    sw.valid=0;
    std::array<pcie_ntb,8> writes{};
    std::array<unsigned,8> space{};
    for(unsigned root=0;root<ingress.size();++root) {
        auto& arb=ingress[root];
        arb.requests=0;
        for(unsigned slot=0;slot<per_node;++slot) {
            unsigned i=root*per_node+slot;
            if(!inputs[i].empty()) arb.requests|=1u<<slot;
            if(ready && inbox[i].size()<8) space[root]|=1u<<slot;
        }
        arb.grant=0;
        arb.eval();
        if(arb.valid) {
            sw.valid|=1u<<root;
            writes[root]=posted_write(inputs[root*per_node+arb.winner].front(),ingress.size(),per_node);
        }
    }
    sw.header0=writes[0].dw0; sw.requester0=writes[0].dw1; sw.window0=writes[0].dw2;
    sw.frame0=writes[0].payload; sw.ready0=space[0];
    sw.header1=writes[1].dw0; sw.requester1=writes[1].dw1; sw.window1=writes[1].dw2;
    sw.frame1=writes[1].payload; sw.ready1=space[1];
    sw.header2=writes[2].dw0; sw.requester2=writes[2].dw1; sw.window2=writes[2].dw2;
    sw.frame2=writes[2].payload; sw.ready2=space[2];
    sw.header3=writes[3].dw0; sw.requester3=writes[3].dw1; sw.window3=writes[3].dw2;
    sw.frame3=writes[3].payload; sw.ready3=space[3];
    sw.header4=writes[4].dw0; sw.requester4=writes[4].dw1; sw.window4=writes[4].dw2;
    sw.frame4=writes[4].payload; sw.ready4=space[4];
    sw.header5=writes[5].dw0; sw.requester5=writes[5].dw1; sw.window5=writes[5].dw2;
    sw.frame5=writes[5].payload; sw.ready5=space[5];
    sw.header6=writes[6].dw0; sw.requester6=writes[6].dw1; sw.window6=writes[6].dw2;
    sw.frame6=writes[6].payload; sw.ready6=space[6];
    sw.header7=writes[7].dw0; sw.requester7=writes[7].dw1; sw.window7=writes[7].dw2;
    sw.frame7=writes[7].payload; sw.ready7=space[7];
    sw.eval();
    if(sw.rejected) throw std::runtime_error("rejected PCIe peer write");
    const unsigned address[]={sw.addr0,sw.addr1,sw.addr2,sw.addr3,sw.addr4,sw.addr5,sw.addr6,sw.addr7};
    const uint64_t data[]={sw.out0,sw.out1,sw.out2,sw.out3,sw.out4,sw.out5,sw.out6,sw.out7};
    for(unsigned port=0;port<ingress.size();++port) {
        if(sw.stalled & (1u<<port)) ++blocked;
        if(sw.delivered & (1u<<port)) {
            auto slot=(address[port]>>12)&15;
            inbox.at(port*per_node+slot).push_back(Frame::unpack(data[port]));
            ++remote;
        }
        auto& arb=ingress[port];
        arb.grant=(sw.accepted>>port)&1;
        if(arb.grant) inputs[port*per_node+arb.winner].pop_front();
        arb.edge();
    }
    sw.edge();
}

std::optional<Frame> Network::receive(unsigned dst) {
    auto& q=inbox.at(dst);
    if (q.empty()) return {};
    auto f=q.front();
    q.pop_front();
    return f;
}
}
