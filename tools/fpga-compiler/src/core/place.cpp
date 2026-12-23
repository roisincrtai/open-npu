#include "fabric.hpp"
#include <sstream>

namespace fpga {
Fabric Fabric::read(std::istream& s) {
    Fabric f{};
    string tag,extra;
    if(!(s>>tag>>f.rows>>f.lanes>>f.inputs>>f.registers>>f.outputs>>f.k) ||
       (tag!="ONFAB1" && tag!="ONFAB2") ||
       (tag=="ONFAB2" && (!(s>>f.banks>>f.address>>f.width) || !f.banks || f.banks>256 ||
           !f.address || f.address>20 || !f.width || f.width>64)) || (s>>extra) || !f.rows || !f.lanes || !f.outputs ||
       f.k<3 || f.k>6 || f.rows>65536 || f.lanes>65536 ||
       f.inputs>65536 || f.registers>65536 || f.outputs>65536 ||
       size_t(f.rows)*f.lanes>1000000)
        throw std::invalid_argument("invalid fabric geometry");
    return f;
}
unsigned Fabric::select_bits() const {
    unsigned bits=1;
    while((1u<<bits)<tracks()) ++bits;
    return bits;
}
size_t Fabric::bits() const {
    return size_t(rows)*lanes*((1u<<k)+k*select_bits())+
           destinations()*select_bits();
}

// Place producers in dependency order. A value still needed past its
// immediate consumer row reserves a forwarding LUT on every crossed row.
Layout place(const Netlist& g,Fabric f) {
    if(g.arity>f.k || g.inputs.size()>f.inputs || g.state.size()>f.registers || g.outputs.size()>f.outputs)
        throw std::invalid_argument("design exceeds selected fabric I/O, state or LUT capacity");
    Layout layout{f,{},g.next};
    layout.sinks.resize(f.registers);
    layout.sinks.insert(layout.sinks.end(),g.outputs.begin(),g.outputs.end());
    layout.sinks.resize(f.outputs+f.registers);
    if(g.banks.size()>f.banks) throw std::invalid_argument("insufficient RAM banks");
    for(auto& ram:g.banks) {
        if(ram.address!=f.address || ram.width!=f.width)
            throw std::invalid_argument("incompatible RAM bank geometry");
        layout.sinks.insert(layout.sinks.end(),ram.ports.begin(),ram.ports.end());
    }
    layout.sinks.resize(f.destinations());
    auto order=g.order();
    std::map<unsigned,unsigned> depth,last;
    for(auto id:order) {
        unsigned level=1;
        for(auto p:g.nodes[id].pins) level=std::max(level,depth[p]+1);
        depth[id]=level;
        if(level>f.rows) throw std::runtime_error("logic depth exceeds fabric rows");
    }
    // Latest legal layer reduces the live range of result and side inputs.
    std::map<unsigned,unsigned> stage;
    for(auto id:layout.sinks) stage[id]=f.rows;
    for(auto it=order.rbegin();it!=order.rend();++it) {
        unsigned id=*it;
        for(auto p:g.nodes[id].pins) {
            unsigned candidate=stage.at(id)-1;
            if(!stage.count(p) || stage.at(p)>candidate) stage[p]=candidate;
        }
    }
    // Balance independent logic into spare slots on earlier rows.
    std::vector<Bits> levels(f.rows+1);
    for(auto id:order) levels[stage.at(id)].push_back(id);
    for(unsigned r=f.rows;r>0;--r) {
        auto& current=levels[r];
        while(current.size()>f.lanes) {
            auto p=std::find_if(current.begin(),current.end(),[&](unsigned id) {
                if(r<=depth.at(id)) return false;
                for(auto src:g.nodes[id].pins)
                    if(!g.nodes[src].pins.empty() && stage.at(src)>=r-1) return false;
                return true;
            });
            if(p==current.end()) throw std::runtime_error("row placement capacity exceeded");
            stage[*p]=r-1;levels[r-1].push_back(*p);current.erase(p);
        }
    }
    for(auto id:order) for(auto p:g.nodes[id].pins)
        last[p]=std::max(last[p],stage.at(id)-1);
    for(auto id:layout.sinks) last[id]=f.rows;
    layout.rows.resize(f.rows);
    for(unsigned r=1;r<=f.rows;++r) {
        auto& row=layout.rows.at(r-1);
        for(auto id:levels[r]) row.push_back({id,false,g.nodes[id].pins,g.nodes[id].truth});
        if(r==f.rows) for(unsigned c:{0u,1u})
            if(last[c]) row.push_back({c,false,{},g.nodes[c].truth});
        if(r>1) for(auto& site:layout.rows.at(r-2))
            if(last[site.net]>=r) row.push_back({site.net,true,{site.net},0xaaaaaaaaaaaaaaaaull});
        if(row.size()>f.lanes) throw std::runtime_error("routing congestion at row "+std::to_string(r));
    }
    return layout;
}
string Layout::placement() const {
    std::ostringstream s;
    s<<"row lane kind net\n";
    for(unsigned r=0;r<rows.size();++r) for(unsigned i=0;i<rows[r].size();++i)
        s<<r<<" "<<i<<" "<<(rows[r][i].relay?"relay":"lut")<<" "<<rows[r][i].net<<"\n";
    for(unsigned b=0;b<fabric.banks;++b)
        s<<"bank "<<b<<" ram "<<(1u<<fabric.address)<<"x"<<fabric.width<<"\n";
    return s.str();
}
}
