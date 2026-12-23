#include "device.hpp"
#include <sstream>

namespace series7 {
namespace {
// This reader has no placement, route report, logical netlist or list of
// features chosen by the writer. Discover sources from the configuration
// and trace each used input backwards through the programmed multiplexers.
struct Reader {
    const Device& d;
    fpga::Netlist g;
    Timing* timing;
    struct Lut { Id tile; string bel,port; };
    std::map<Id,Lut> tables;
    std::map<Id,Id> drivers;
    std::map<string,Id> outputs;
    std::set<Id> visiting;
    vector<Id> registers,memories,clocks;
    Id gclk=none,clk=none;
    unsigned routes=0;
    vector<Id> traced,chain;
    vector<bool> pullup;
    vector<unsigned> length;
    explicit Reader(const Device& device,Timing* report):d(device),timing(report),traced(d.graph.pos.size(),none),pullup(traced.size()),length(traced.size()) {
        // A disconnected IMUX may have a fixed default source in the
        // device database. Consult it only when no programmed arc wins.
        for(auto& t:d.tiles) for(auto& key:t.type->default_high) {
            auto pin=t.type->pins.find(key);
            if(pin!=t.type->pins.end()) pullup.at(d.wires.at(t.first+pin->second))=true;
        }
    }

    bool active(Id ti,const string& name) const {
        auto& t=d.tiles.at(ti);
        auto& bits=t.type->bits.at(name);
        if(bits.empty()) throw runtime_error("empty feature "+name);
        for(int code:bits) {
            unsigned off=std::abs(code)-1;
            unsigned word=t.offset+off%4096/32;
            if(off/4096>=t.frames || word>=t.offset+t.words)
                throw runtime_error("feature outside tile "+name);
            uint32_t data=d.frames.at(t.base+off/4096).at(word);
            if(bool(data&(1u<<(off%32)))!=(code>0)) return false;
        }
        return true;
    }
    void require(Id ti,const string& name) const {
        if(!active(ti,name)) throw runtime_error("missing "+d.tiles[ti].name+"."+name);
    }
    void bind(Id pin,Id id) {
        if(!drivers.emplace(pin,id).second) throw runtime_error("shared physical driver "+to_string(pin));
    }
    void ports(const string& path) {
        std::ifstream in(path);
        string name,pad;
        std::map<string,string> pins;
        std::set<string> used;
        while(in>>name) {
            if(!(in>>pad) || !used.insert(pad).second || !pins.emplace(name,pad).second)
                throw runtime_error("invalid pin assignment");
        }
        if(pins.empty()) throw runtime_error("no package pins");
        for(auto& [label,p]:pins) {
            auto [i,y]=d.pads.at(p);
            auto& tile=d.tiles[i];
            auto io=d.xy.at({tile.pos.x+(tile.type->name=="LIOB33"?1:-1),tile.pos.y});
            string suffix=to_string(y),key="IOB_Y"+suffix+".";
            require(i,key+"PULLTYPE.NONE");
            if(active(i,key+"LVCMOS33_LVTTL.DRIVE.I4")) {
                require(i,key+"LVCMOS12_LVCMOS15_LVCMOS18_LVCMOS25_LVCMOS33_LVTTL_SSTL135_SSTL15.SLEW.SLOW");
                require(io,"OLOGIC_Y"+suffix+".OMUX.D1");
                require(io,"OLOGIC_Y"+suffix+".OQUSED");
                outputs[label]=d.pin(io,"IOI_OLOGIC"+suffix+"_D1");
            } else {
                require(i,key+"LVCMOS25_LVCMOS33_LVTTL.IN");
                require(i,key+"LVCMOS12_LVCMOS15_LVCMOS18_LVCMOS25_LVCMOS33_LVDS_25_LVTTL_SSTL135_SSTL15_TMDS_33.IN_ONLY");
                require(io,"ILOGIC_Y"+suffix+".ZINV_D");
                Id pin=d.pin(io,"IOI_ILOGIC"+suffix+"_O");
                if(label=="clk") clk=pin;
                else {
                    Id id=g.source(label);
                    g.inputs.push_back(id);
                    bind(pin,id);
                }
            }
        }
        if(outputs.empty()) throw runtime_error("no decoded outputs");
    }
    void discover() {
        for(Id i=0;i<d.tiles.size();++i) {
            auto& t=d.tiles[i];
            auto& kind=t.type->name;
            if(!t.frames || t.blocked) continue;
            if(kind=="CLK_BUFG_BOT_R" && active(i,"BUFGCTRL.BUFGCTRL_X0Y0.IN_USE")) {
                require(i,"CLK_BUFG_CK_GCLK0.CLK_BUFG_BUFGCTRL0_O");
                for(string key:{"ZINV_CE0","ZINV_S0","IS_IGNORE0_INVERTED","IS_IGNORE1_INVERTED"})
                    require(i,"BUFGCTRL.BUFGCTRL_X0Y0."+key);
                gclk=d.pin(i,"CLK_BUFG_CK_GCLK0");
                if(clk==none || root(d.pin(i,"CLK_BUFG_BUFGCTRL0_I0"))!=clk)
                    throw runtime_error("wrong clock input");
            }
            if((kind=="BRAM_L" || kind=="BRAM_R") && active(i,"RAMB18_Y0.IN_USE")) {
                memories.push_back(i);
                fpga::Bank block{11,8,{},{}};
                for(unsigned j=0;j<8;++j) {
                    Id q=g.source("ram_q");
                    block.q.push_back(q);
                    bind(d.pin(i,"BRAM_FIFO18_DOADO"+to_string(j)),q);
                }
                g.banks.push_back(block);
            }
            if(kind.rfind("CLBL",0)!=0 || t.sites.size()!=2) continue;
            bool mixed=kind.substr(0,5)=="CLBLM";
            for(unsigned s=0;s<2;++s) for(char c='A';c<='D';++c) {
                string slice=s?"SLICEL_X1.":mixed?"SLICEM_X0.":"SLICEL_X0.";
                string bank=kind.substr(0,5)+(s?"_L_":mixed?"_M_":"_LL_");
                Id lut=d.pin(i,bank+c);
                tables.emplace(lut,Lut{i,slice+c,bank+c});
                if(!active(i,slice+c+"FFMUX.O6")) continue;
                require(i,slice+"NOCLKINV");
                require(i,slice+c+"FF.ZINI");
                require(i,slice+c+"FF.ZRST");
                clocks.push_back(d.pin(i,bank+"CLK"));
                Id q=g.source(t.name+"_"+bank+c);
                g.state.push_back(q);
                registers.push_back(lut);
                bind(d.pin(i,bank+c+"Q"),q);
            }
        }
    }
    Id root(Id pin) {
        auto& graph=d.graph;
        chain.clear();
        while(traced[pin]==none) {
            Id next=none;
            for(Id i=graph.start.at(pin);i<graph.start.at(pin+1);++i) {
                auto arc=graph.arcs[i];
                auto tile=arc.feature>>12;
                auto& sw=d.tiles[tile].type->switches.at(arc.feature&4095);
                if(!active(tile,sw.key)) continue;
                if(sw.key.rfind("HCLK_LEAF_",0)==0)
                    require(tile,"ENABLE_BUFFER."+sw.key.substr(sw.key.find('.')+1));
                if(next!=none && next!=arc.src) throw runtime_error("multiple decoded drivers on "+to_string(pin));
                next=arc.src;
            }
            if(next==none) break;
            traced[pin]=none-1;
            chain.push_back(pin);
            ++routes;
            pin=next;
        }
        if(traced[pin]==none-1) throw runtime_error("cyclic route");
        if(traced[pin]==none) traced[pin]=pin;
        auto distance=length[pin];
        for(auto it=chain.rbegin();it!=chain.rend();++it) {
            traced[*it]=traced[pin];
            length[*it]=++distance;
        }
        return traced[pin];
    }
    Id signal(Id pin) {
        Id w=root(pin);
        if(drivers.count(w)) return drivers.at(w);
        if(!tables.count(w)) {
            if(pullup.at(w)) return 1;
            throw runtime_error("undriven physical input "+to_string(pin)+" ending at "+to_string(w));
        }
        if(!visiting.insert(w).second) throw runtime_error("combinational feedback in configuration");
        auto& loc=tables.at(w);
        uint64_t value=0;
        for(unsigned b=0;b<64;++b)
            if(active(loc.tile,loc.bel+"LUT.INIT["+(b<10?"0":"")+to_string(b)+"]")) value|=1ull<<b;
        Id id=value?1:0;
        if(value && value!=~uint64_t(0)) {
            unsigned n=6;
            // Each unused upper LUT pin duplicates both halves of the table.
            while(n>1) {
                unsigned shift=1u<<(n-1);
                if(((value^(value>>shift))&((1ull<<shift)-1))!=0) break;
                --n;
            }
            fpga::Bits inputs;
            fpga::Bits distances;
            for(unsigned j=1;j<=n;++j) {
                auto src=d.pin(loc.tile,loc.port+to_string(j));
                inputs.push_back(signal(src));
                if(timing) distances.push_back(length.at(src));
            }
            id=g.source("");
            if(timing) timing->routes.emplace(id,std::move(distances));
            g.nodes[id]={inputs,value,{}};
        }
        visiting.erase(w);
        bind(w,id);
        return id;
    }
    void memory(Id t,fpga::Bank& bank) {
        auto pin=[&](string key) {return d.pin(t,"BRAM_FIFO18_"+key);};
        for(string key:{"ZINV_CLKARDCLK","ZINV_CLKBWRCLK","ZINV_ENARDEN","ZINV_ENBWREN",
                       "ZINV_RSTRAMARSTRAM","ZINV_RSTRAMB","READ_WIDTH_A_9","WRITE_WIDTH_B_9",
                       "WRITE_MODE_A_READ_FIRST","WRITE_MODE_B_READ_FIRST","RDADDR_COLLISION_HWCONFIG_DELAYED_WRITE"})
            require(t,"RAMB18_Y0."+key);
        for(unsigned j=0;j<18;++j) require(t,"RAMB18_Y0.ZINIT_A["+to_string(j)+"]");
        clocks.push_back(pin("CLKARDCLK"));
        clocks.push_back(pin("CLKBWRCLK"));
        if(signal(pin("RSTRAMARSTRAM")) || signal(pin("RSTRAMB"))) throw runtime_error("RAM reset asserted");
        for(unsigned j=0;j<4;++j)
            if(signal(pin("WEA"+to_string(j)))) throw runtime_error("RAM A port writable");
        for(unsigned j=0;j<8;++j)
            if(signal(pin("WEBWE"+to_string(j)))!=1) throw runtime_error("RAM B port disabled");
        auto input=[&](string key) {
            auto wire=pin(key);
            auto net=signal(wire);
            bank.ports.push_back(net);
            if(timing) timing->sinks.push_back({net,length.at(wire),Timing::Kind::ram,d.tiles[t].name+"."+key});
        };
        input("ENARDEN");
        for(unsigned j=3;j<=13;++j) input("ADDRARDADDR"+to_string(j));
        input("ENBWREN");
        for(unsigned j=3;j<=13;++j) input("ADDRBWRADDR"+to_string(j));
        for(unsigned j=0;j<8;++j) input("DIBDI"+to_string(j));
    }
    fpga::Netlist run(const string& path) {
        ports(path);
        discover();
        for(auto lut:registers) {
            auto q=g.state.at(g.next.size());
            g.next.push_back(signal(lut));
            if(timing) timing->sinks.push_back({g.next.back(),0,Timing::Kind::ff,g.nodes[q].name});
        }
        for(unsigned j=0;j<memories.size();++j) memory(memories[j],g.banks[j]);
        for(auto pin:clocks) if(gclk==none || root(pin)!=gclk) throw runtime_error("clock tree disconnected");
        for(auto& [label,pin]:outputs) {
            g.labels.push_back(label);
            g.outputs.push_back(signal(pin));
            if(timing) timing->sinks.push_back({g.outputs.back(),length.at(pin),Timing::Kind::pad,label});
        }
        g.clock=!clocks.empty();
        std::cerr<<"Image extraction: "<<g.state.size()<<" registers, "<<g.banks.size()
                 <<" memories, "<<routes<<" distinct selected switches\n";
        return std::move(g);
    }
};
}
fpga::Netlist extract(const Device& d,const string& path,Timing* timing) {return Reader(d,timing).run(path);}
}
