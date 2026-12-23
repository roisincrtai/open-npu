#include "netlist.hpp"
#include "module.hpp"
#include <memory>

namespace fpga {
namespace {
using Library=std::map<string,hdl::Circuit>;
struct Scope {
    const hdl::Circuit& rtl;
    Netlist& graph;
    string prefix;
    std::map<string,Bits> values;
    std::map<string,std::function<Bits()>> drivers;
    std::set<string> pending;
    std::vector<std::unique_ptr<Scope>> children;
    std::map<string,unsigned> offsets;
    Arrays arrays;
    bool opaque=false;
    struct RamPort {
        unsigned bank;
        string address;
        const hdl::Write *read, *write;
    };
    std::map<string,RamPort> memories;
    // Infer a bank only when the synchronous read owns its whole destination.
    // Never approximate an asynchronous or multiported access.
    void infer(const string& id,const hdl::Net& net) {
        const hdl::Write *read=nullptr,*write=nullptr;
        string address;
        for(auto& wr:rtl.writes) {
            if(wr.target==id) {
                if(write) throw std::invalid_argument("multiple RAM writes to "+id);
                write=&wr;
            }
            if(wr.value.rfind(id+"[",0)==0 && wr.value.back()==']') {
                if(read) throw std::invalid_argument("multiple RAM reads from "+id);
                read=&wr;
                address=wr.value.substr(id.size()+1,wr.value.size()-id.size()-2);
            }
        }
        unsigned bits=0;
        while(bits<20 && (1u<<bits)<net.depth) ++bits;
        if(!read || !write || !bits || (1u<<bits)!=net.depth || !read->index.empty() ||
           rtl.nets.at(read->target).width!=net.width ||
           std::count_if(rtl.writes.begin(),rtl.writes.end(),[&](auto& w){return w.target==read->target;})!=1)
            throw std::invalid_argument("unsupported RAM access pattern for "+prefix+id);
        Bank bank{bits,net.width,{},{}};
        for(unsigned j=0;j<net.width;++j)
            bank.q.push_back(graph.source(label(read->target,j)));
        values.emplace(read->target,bank.q);
        memories.emplace(id,RamPort{unsigned(graph.banks.size()),address,read,write});
        graph.banks.push_back(bank);
    }
    void bind_memory(const RamPort& port) {
        auto& ram=graph.banks.at(port.bank);
        auto append=[&](Bits bits){ram.ports.insert(ram.ports.end(),bits.begin(),bits.end());};
        append(lower(port.read->guard,0));
        append(lower(port.address,ram.address));
        append(lower(port.write->guard,0));
        append(lower(port.write->index,ram.address));
        append(lower(port.write->value,ram.width));
    }
    string label(const string& name,unsigned bit) const {
        return prefix+name+"["+std::to_string(bit)+"]";
    }
    void drive(const string& name,std::function<Bits()> driver) {
        if(values.count(name)||!drivers.emplace(name,driver).second)
            throw std::invalid_argument("multiple drivers on "+prefix+name);
    }
    Bits resolve(const string& name) {
        if(name=="clk") throw std::invalid_argument("clock as data");
        if(values.count(name)) return values.at(name);
        if(!drivers.count(name)) throw std::invalid_argument("undriven "+prefix+name);
        if(!pending.insert(name).second) throw std::invalid_argument("combinational loop at "+prefix+name);
        auto v=drivers.at(name)();
        pending.erase(name);
        values[name]=v;
        return v;
    }
    Bits lower(const string& expr,unsigned width) {
        return expression(graph,expr,width,[&](const string& n){return resolve(n);},arrays);
    }
    Scope(const Library& lib,Netlist& g,const string& name,string path=""):
            rtl(lib.at(name)),graph(g),prefix(path) {
        if(!rtl.writes.empty() && (!rtl.nets.count("clk") || rtl.nets.at("clk").kind!="input wire"
                                 || rtl.nets.at("clk").width!=1))
            throw std::invalid_argument("posedge clk must be a scalar port");
        // A board top can tie off an entire asynchronous memory path.
        // Mark each output independently and prove it is absent from every
        // live cone after constant propagation. A live output is a hard error.
        opaque=!prefix.empty() && rtl.children.empty() && !rtl.writes.empty() &&
            std::all_of(rtl.writes.begin(),rtl.writes.end(),[&](const auto& w) {
                return rtl.nets.at(w.target).depth>32;
            });
        if(opaque) {
            for(auto& [id,net]:rtl.nets) if(net.kind=="output wire")
                for(unsigned bit=0;bit<net.width;++bit) {
                    unsigned v=graph.source(label(id,bit));
                    values[id].push_back(v);
                    graph.unsupported.insert(v);
                }
            return;
        }
        for(const auto& [id,net]:rtl.nets) if(net.depth) {
            if(net.kind!="logic") throw std::invalid_argument("unsupported array port "+id);
            if(net.depth<=32 && !(net.depth&(net.depth-1))) arrays[id]=net.width;
            else infer(id,net);
        }
        for(const auto& [id,net]:rtl.nets) {
            if(memories.count(id) || values.count(id)) continue;
            bool reg=net.kind=="logic" || net.kind=="output logic";
            if(!reg && (!prefix.empty() || net.kind!="input wire" || id=="clk")) continue;
            if(reg) offsets[id]=graph.state.size();
            for(unsigned bit=0;bit<net.width*std::max(net.depth,1u);++bit) {
                unsigned v=graph.source(label(id,bit));
                values[id].push_back(v);
                (reg?graph.state:graph.inputs).push_back(v);
                if(reg) graph.next.push_back(v);
            }
        }
        for(const auto& [id,expr]:rtl.equations) {
            auto width=rtl.nets.at(id).width;
            drive(id,[this,text=expr,width]{return lower(text,width);});
        }
        for(const auto& [instance,child]:rtl.children) {
            children.push_back(std::make_unique<Scope>(lib,graph,child.type,prefix+instance+"."));
            Scope* sub=children.back().get();
            for(const auto& [port,net]:child.ports) {
                if(port=="clk") {
                    if(net!="clk") throw std::invalid_argument("generated clock at "+instance);
                } else if(sub->rtl.nets.at(port).kind=="input wire")
                    sub->drive(port,[this,key=net]{return resolve(key);});
                else drive(net,[sub,key=port]{return sub->resolve(key);});
            }
        }
    }
    void finish() {
        if(opaque) return;
        for(auto& child:children) child->finish();
        std::set<string> written;
        for(auto& [id,port]:memories) bind_memory(port);
        for(auto& wr:rtl.writes) {
            if(!offsets.count(wr.target)) continue; // RAM port already bound
            unsigned offset=offsets.at(wr.target),width=rtl.nets.at(wr.target).width;
            auto guard=lower(wr.guard,0).front();
            auto value=lower(wr.value,width);
            unsigned depth=rtl.nets.at(wr.target).depth;
            Bits index;
            if(depth) index=lower(wr.index,32);
            for(unsigned row=0;row<std::max(1u,depth);++row) {
                unsigned enable=guard;
                for(unsigned j=0;(1u<<j)<depth;++j) {
                    unsigned selected=(row>>j)&1?index[j]:graph.inv(index[j]);
                    enable=graph.binary(enable,selected,8);
                }
                for(unsigned i=0;i<width;++i) {
                    auto& q=graph.next[offset+row*width+i];
                    q=graph.mux(enable,value[i],q);
                }
            }
            written.insert(wr.target);
        }
        if(written.size()!=offsets.size()) throw std::invalid_argument("undriven register in "+rtl.name);
        for(const auto& [id,driver]:drivers) resolve(id);
        if(prefix.empty()) for(const auto& [id,net]:rtl.nets) if(net.kind.find("output ")==0) {
            auto bits=resolve(id);
            for(unsigned i=0;i<bits.size();++i) {
                graph.outputs.push_back(bits[i]);graph.labels.push_back(label(id,i));
            }
        }
    }
};
}
Netlist synthesize(const std::vector<string>& files,const string& top,unsigned arity) {
    Library lib;
    for(const auto& file:files) {
        hdl::Module module(file);
        lib.emplace(module.circuit().name,module.circuit());
    }
    if(!lib.count(top)) throw std::invalid_argument("top module not found: "+top);
    Netlist graph;
    if(arity<3 || arity>6) throw std::invalid_argument("supported LUT width is 3 through 6");
    graph.arity=arity;
    graph.clock=lib.at(top).nets.count("clk");
    Scope root(lib,graph,top);
    root.finish();
    graph.verify_live_cones();
    if(graph.outputs.empty()) throw std::invalid_argument("no outputs");
    return graph;
}
}
