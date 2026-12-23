#include "netlist.hpp"
#include <sstream>

namespace fpga {
unsigned Netlist::source(const string& label) {
    nodes.push_back({{},0,label});
    return nodes.size()-1;
}

// Construct a feasible six-input cut by absorbing upstream gates. Compose
// Boolean tables at the cut, remove redundant arguments, then hash-cons.
unsigned Netlist::gate(unsigned a,unsigned b,unsigned c,unsigned mask) {
    if(mask==0xca && (a==b || c<2)) return c==1?b:a;
    if(mask==0x8 && (!a || !b || a==b)) return a==b?a:0;
    if(mask==0x6 && (!a || !b || a==b)) return a==b?0:a+b;
    std::set<unsigned> leaves,absorbed;
    for(auto x:{a,b,c}) if(x>=2) leaves.insert(x);
    for(;;) {
        unsigned pick=0;
        for(auto x:leaves) if(!nodes[x].pins.empty() && !absorbed.count(x)) {
            auto trial=leaves;
            trial.erase(x);
            trial.insert(nodes[x].pins.begin(),nodes[x].pins.end());
            if(trial.size()<=arity) pick=x;
        }
        if(!pick) break;
        // A node can have both a direct and an indirect path to the root.
        leaves.erase(pick);
        leaves.insert(nodes[pick].pins.begin(),nodes[pick].pins.end());
        absorbed.insert(pick);
    }
    Bits pins(leaves.begin(),leaves.end());
    uint64_t truth=0;
    for(unsigned row=0;row<(1u<<pins.size());++row) {
        auto eval=[&](auto&& self,unsigned id)->unsigned {
            if(id<2) return id;
            auto p=std::lower_bound(pins.begin(),pins.end(),id);
            if(p!=pins.end() && *p==id) return (row>>(p-pins.begin()))&1;
            const auto& n=nodes[id];
            unsigned index=0,shift=0;
            for(auto child:n.pins) index|=self(self,child)<<(shift++);
            return (n.truth>>index)&1;
        };
        unsigned key=eval(eval,a)|(eval(eval,b)<<1)|(eval(eval,c)<<2);
        truth|=uint64_t((mask>>key)&1)<<row;
    }
    for(int p=int(pins.size())-1;p>=0;--p) {
        unsigned bit=1u<<p;
        bool used=false;
        uint64_t compact=0;
        for(unsigned r=0;r<(1u<<(pins.size()-1));++r) {
            unsigned k=(r&(bit-1))|((r&~(bit-1))<<1);
            if(((truth>>k)^(truth>>(k+bit)))&1) {used=true;break;}
            compact|=((truth>>k)&1)<<r;
        }
        if(!used) {pins.erase(pins.begin()+p);truth=compact;}
    }
    if(pins.empty()) return truth&1;
    if(pins.size()==1 && truth==2) return pins.front();
    for(unsigned n=1u<<pins.size();n<64;n*=2) truth|=truth<<n;
    auto key=std::make_pair(pins,truth);
    auto found=table.find(key);
    if(found!=table.end()) return found->second;
    if(nodes.size()>=3000000) throw std::runtime_error("logic expansion limit");
    unsigned id=nodes.size();
    nodes.push_back({pins,truth,{}});
    table.emplace(key,id);
    return id;
}

void Netlist::verify_live_cones() const {
    auto check=[&](unsigned id) {
        if(unsupported.count(id))
            throw std::invalid_argument("unsupported RAM access pattern for "+nodes.at(id).name);
    };
    for(auto id:order()) for(auto pin:nodes[id].pins) check(pin);
    for(auto id:outputs) check(id);
    for(auto id:next) check(id);
    for(auto& ram:banks) for(auto id:ram.ports) check(id);
}

Bits Netlist::order() const {
    Bits work;
    std::set<unsigned> seen;
    auto visit=[&](auto&& self,unsigned id)->void {
        if(nodes[id].pins.empty() || !seen.insert(id).second) return;
        for(auto p:nodes[id].pins) self(self,p);
        work.push_back(id);
    };
    for(auto& ram:banks) for(auto root:ram.ports) visit(visit,root);
    for(auto root:next) visit(visit,root);
    for(auto root:outputs) visit(visit,root);
    return work;
}
string Netlist::dump() const {
    std::ostringstream s;
    s<<"ONNET 1\nCONST 0 0\nCONST 1 1\n";
    for(auto id:inputs) s<<"INPUT "<<id<<" "<<nodes[id].name<<"\n";
    for(unsigned i=0;i<state.size();++i)
        s<<"DFF "<<state[i]<<" "<<next.at(i)<<" "<<nodes[state[i]].name<<"\n";
    for(auto& ram:banks) {
        s<<"RAM "<<ram.address<<" "<<ram.width;
        for(auto id:ram.q) s<<" "<<id;
        s<<" PORTS";
        for(auto id:ram.ports) s<<" "<<id;
        s<<"\n";
    }
    for(auto id:order()) {
        s<<"LUT"<<arity<<" "<<id<<" "<<std::hex<<nodes[id].truth<<std::dec;
        for(auto p:nodes[id].pins) s<<" "<<p;
        s<<"\n";
    }
    for(unsigned i=0;i<outputs.size();++i) s<<"OUTPUT "<<outputs[i]<<" "<<labels[i]<<"\n";
    return s.str();
}
}
