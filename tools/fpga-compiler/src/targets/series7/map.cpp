#include "device.hpp"
#include <sstream>
#include <functional>
#include <iomanip>

namespace series7 {
namespace {
struct Mapping {
    Device& d;
    fpga::Netlist& g;
    Circuit circuit;
    std::map<Id,Id> sources,owners;
    std::map<Id,vector<Id>> loads;
    vector<Id> clocks;
    vector<Tree::Step> switches;
    vector<fpga::Bank> physical_banks;
    struct Lut {Id tile;string key;};
    vector<Lut> luts;
    std::map<Id,Id> packed;
    std::ofstream placement;
    Id gclk=none;
    Mapping(Device& device,fpga::Netlist& design,const string& out):d(device),g(design),placement(out+"/sites.place") {
        placement.exceptions(std::ios::badbit|std::ios::failbit);
    }
    void drive(Id net,Id wire) {
        if(!sources.emplace(net,wire).second) throw runtime_error("multiple sources "+to_string(net));
        circuit.fixed.emplace(net,d.graph.pos.at(wire));
    }
    void sink(Id net,Id wire,bool fixed=true) {
        auto [it,ok]=owners.emplace(wire,net);
        if(!ok) {
            if(it->second!=net) throw runtime_error("conflicting destination "+to_string(wire));
            return;
        }
        loads[net].push_back(wire);
        if(fixed) circuit.targets.emplace_back(net,d.graph.pos.at(wire));
    }
    void io(const string& path) {
        std::ifstream in(path);
        std::map<string,string> pads;
        std::set<string> used;
        string port,pad;
        while(in>>port) {
            if(!(in>>pad)) throw runtime_error("missing pin for "+port);
            if(!pads.emplace(port,pad).second || !used.insert(pad).second) throw runtime_error("duplicate pin assignment");
        }
        auto connect=[&](string name,Id id,bool input) {
            if(!pads.count(name) || !d.pads.count(pads.at(name))) throw runtime_error("missing package pin for "+name);
            auto [tile,y]=d.pads.at(pads.at(name));
            string suffix=to_string(y);
            auto& t=d.tiles[tile];
            if(t.type->name!="RIOB33" && t.type->name!="LIOB33") throw runtime_error("unsupported pad "+t.name);
            auto io=d.xy.at({t.pos.x+(t.type->name=="RIOB33"?-1:1),t.pos.y});
            string prefix="IOB_Y"+suffix+".";
            d.set(tile,prefix+"PULLTYPE.NONE");
            if(input) {
                d.set(tile,prefix+"LVCMOS25_LVCMOS33_LVTTL.IN");
                d.set(tile,prefix+"LVCMOS12_LVCMOS15_LVCMOS18_LVCMOS25_LVCMOS33_LVDS_25_LVTTL_SSTL135_SSTL15_TMDS_33.IN_ONLY");
                d.set(io,"ILOGIC_Y"+suffix+".ZINV_D");
                drive(id,d.pin(io,"IOI_ILOGIC"+suffix+"_O"));
            } else {
                d.set(tile,prefix+"LVCMOS33_LVTTL.DRIVE.I4");
                d.set(tile,prefix+"LVCMOS12_LVCMOS15_LVCMOS18_LVCMOS25_LVCMOS33_LVTTL_SSTL135_SSTL15.SLEW.SLOW");
                d.set(io,"OLOGIC_Y"+suffix+".OMUX.D1");
                d.set(io,"OLOGIC_Y"+suffix+".OQUSED");
                sink(id,d.pin(io,"IOI_OLOGIC"+suffix+"_D1"));
            }
            placement<<"pad "<<name<<" "<<pads.at(name)<<" "<<t.name<<" "<<y<<" "<<id<<"\n";
            pads.erase(name);
        };
        if(g.clock) {
            Id clock=g.source("clk");
            connect("clk",clock,true);
            for(Id i=0;i<d.tiles.size();++i) if(d.tiles[i].type->name=="CLK_BUFG_BOT_R") {
                sink(clock,d.pin(i,"CLK_BUFG_BUFGCTRL0_I0"));
                d.set(i,"CLK_BUFG_CK_GCLK0.CLK_BUFG_BUFGCTRL0_O");
                for(string key:{"IN_USE","ZINV_CE0","ZINV_S0","IS_IGNORE0_INVERTED","IS_IGNORE1_INVERTED"})
                    d.set(i,"BUFGCTRL.BUFGCTRL_X0Y0."+key);
                gclk=d.pin(i,"CLK_BUFG_CK_GCLK0");
                break;
            }
            if(gclk==none) throw runtime_error("no clock source");
        }
        for(auto id:g.inputs) connect(g.nodes[id].name,id,true);
        for(Id j=0;j<g.outputs.size();++j) connect(g.labels.at(j),g.outputs[j],false);
        if(!pads.empty()) throw runtime_error("unbound constraint "+pads.begin()->first);
    }
    void clock_tree() {
        std::set<Id> connected{gclk},pending;
        auto link=[&](auto&& self,Id wire)->bool {
            if(connected.count(wire)) return true;
            if(!pending.insert(wire).second) return false;
            for(Id i=d.graph.start[wire];i<d.graph.start[wire+1];++i) {
                auto arc=d.graph.arcs[i];
                auto& tile=d.tiles[arc.feature>>12];
                auto& key=tile.type->switches[arc.feature&4095].key;
                if(tile.type->name.rfind("INT_",0)==0 && key.find(".GCLK_")==string::npos) continue;
                if(key.find("HCLK_LEAF_")==0 && key.find(".HCLK_CK_BUFHCLK")==string::npos) continue;
                if(!self(self,arc.src)) continue;
                if(key.find("HCLK_LEAF_")==0)
                    d.set(arc.feature>>12,"ENABLE_BUFFER."+key.substr(key.find('.')+1));
                switches.push_back({wire,i});
                d.apply(arc.feature);
                connected.insert(wire);
                pending.erase(wire);
                return true;
            }
            pending.erase(wire);
            return false;
        };
        for(auto clk:clocks) if(!link(link,clk)) throw runtime_error("clock disconnected "+to_string(clk));
        std::cerr<<connected.size()<<" clock resources\n";
    }
    // RAMB18E1 in true dual port mode, 2048 x 9, with separate read
    // and write clocks tied together. Parity is unused. Register the high
    // read address on enabled reads so stalled reads hold the correct bank.
    void memories() {
        vector<Id> available;
        for(Id t=0;t<d.tiles.size();++t) {
            auto& tile=d.tiles[t];
            if(!tile.blocked && (tile.type->name=="BRAM_L" || tile.type->name=="BRAM_R"))
                available.push_back(t);
        }
        std::sort(available.begin(),available.end(),[&](Id a,Id b){
            auto u=d.tiles[a].pos,v=d.tiles[b].pos;
            return std::pair{u.x,u.y}<std::pair{v.x,v.y};
        });
        unsigned need=0;
        for(auto& ram:g.banks) need+=((ram.width+7)/8)<<(ram.address>11?ram.address-11:0);
        if(need>available.size()) throw runtime_error("insufficient RAM sites");
        unsigned count=0;
        for(auto& ram:g.banks) {
            unsigned a=ram.address,w=ram.width,groups=1u<<(a>11?a-11:0);
            auto& p=ram.ports;
            vector<Id> select;
            for(unsigned j=11;j<a;++j) {
                auto id=g.source("bank_select");
                select.push_back(id);g.state.push_back(id);
                g.next.push_back(g.mux(p[0],p[1+j],id));
            }
            vector<vector<Id>> result(w);
            for(unsigned b=0;b<groups;++b) {
                Id wr=p[1+a];
                for(unsigned j=11;j<a;++j) {
                    Id bit=p[2+a+j];
                    wr=g.binary(wr,((b>>(j-11))&1)?bit:g.inv(bit),8);
                }
                for(unsigned byte=0;byte<w;byte+=8) {
                    Id t=available[uint64_t(count++)*available.size()/need];
                    placement<<"ram "<<d.tiles[t].name<<" RAMB18_Y0 "<<ram.q[0]<<" "<<b<<" "<<byte<<"\n";
                    auto pin=[&](string s){return d.pin(t,"BRAM_FIFO18_"+s);};
                    for(string key:{"IN_USE","ZINV_CLKARDCLK","ZINV_CLKBWRCLK","ZINV_ENARDEN","ZINV_ENBWREN",
                            "ZINV_RSTRAMARSTRAM","ZINV_RSTRAMB","READ_WIDTH_A_9","WRITE_WIDTH_B_9",
                            "WRITE_MODE_A_READ_FIRST","WRITE_MODE_B_READ_FIRST","RDADDR_COLLISION_HWCONFIG_DELAYED_WRITE"})
                        d.set(t,"RAMB18_Y0."+key);
                    for(unsigned j=0;j<18;++j) d.set(t,"RAMB18_Y0.ZINIT_A["+to_string(j)+"]");
                    clocks.push_back(pin("CLKARDCLK"));clocks.push_back(pin("CLKBWRCLK"));
                    sink(p[0],pin("ENARDEN"));sink(wr,pin("ENBWREN"));
                    for(auto port:{"RSTRAMARSTRAM","RSTRAMB"}) sink(0,pin(port));
                    for(unsigned j=0;j<4;++j) sink(0,pin("WEA"+to_string(j)));
                    for(unsigned j=0;j<8;++j) sink(1,pin("WEBWE"+to_string(j)));
                    for(unsigned j=0;j<std::min(11u,a);++j) {
                        sink(p[1+j],pin("ADDRARDADDR"+to_string(j+3)));
                        sink(p[a+2+j],pin("ADDRBWRADDR"+to_string(j+3)));
                    }
                    fpga::Bank block{11,std::min(w-byte,8u),{},{p[0]}};
                    for(unsigned j=0;j<11;++j) block.ports.push_back(j<a?p[1+j]:1);
                    block.ports.push_back(wr);
                    for(unsigned j=0;j<11;++j) block.ports.push_back(j<a?p[2+a+j]:1);
                    for(unsigned j=0;j<8 && byte+j<w;++j) {
                        block.ports.push_back(p[2*a+2+byte+j]);
                        sink(p[2*a+2+byte+j],pin("DIBDI"+to_string(j)));
                        Id id=g.source("ram_q");
                        drive(id,pin("DOADO"+to_string(j)));
                        result[byte+j].push_back(id);
                        block.q.push_back(id);
                    }
                    physical_banks.push_back(block);
                }
            }
            for(unsigned j=0;j<w;++j) {
                auto& words=result[j];
                for(auto bit:select) {
                    for(unsigned k=0;k<words.size()/2;++k) words[k]=g.mux(bit,words[2*k+1],words[2*k]);
                    words.resize(words.size()/2);
                }
                // Keep the externally visible net ID at the output mux.
                g.nodes[ram.q[j]]={{words[0]},0xaaaaaaaaaaaaaaaaull,{}};
            }
        }
        g.banks.clear();
        // Keep address decode gates that terminate exclusively at hard pins.
        for(auto& [net,_]:loads) g.outputs.push_back(net);
        std::cerr<<count<<" RAMB18 sites\n";
    }
    void logic() {
        vector<Site> sites;
        std::set<int> unsupported;
        for(auto& t:d.tiles) if(t.type->name.find("UTURN")!=string::npos) unsupported.insert(t.pos.x);
        for(Id i=0;i<d.tiles.size();++i) {
            auto& t=d.tiles[i];
            if(t.type->name.rfind("CLBL",0)!=0 || t.blocked || t.sites.size()!=2) continue;
            if(unsupported.count(t.pos.x+(t.type->name.back()=='L'?1:-1))) continue;
            for(unsigned j=0;j<8;++j) sites.push_back({t.pos,i,j});
        }
        for(auto id:{0u,1u}) circuit.cells.push_back({id,g.nodes[id].truth,{}});
        // A single-fanout next-state LUT can drive O6 -> FF locally.
        // Count hard RAM and pad destinations as well as logic consumers.
        auto order=g.order();
        vector<unsigned> uses(g.nodes.size());
        for(auto id:g.outputs) ++uses[id];
        for(auto id:g.next) ++uses[id];
        for(auto id:order) for(auto p:g.nodes[id].pins) ++uses[p];
        for(unsigned j=0;j<g.state.size();++j) {
            Id q=g.state[j],input=g.next[j];
            auto& lut=g.nodes[input];
            if(uses[input]==1 && !lut.pins.empty()) {
                packed.emplace(q,input);
                circuit.cells.push_back({q,lut.truth,lut.pins,true});
                uses[input]=0;
            } else circuit.cells.push_back({q,0xaaaaaaaaaaaaaaaaull,{input},true});
        }
        for(auto id:order) if(uses[id])
            circuit.cells.push_back({id,g.nodes[id].truth,g.nodes[id].pins});
        std::cerr<<packed.size()<<" local LUT/FF pairs, "<<sites.size()<<" legal sites\n";
        auto placed=place(circuit,std::move(sites));
        for(unsigned i=0;i<placed.size();++i) {
            auto [pos,t,slot]=placed[i];
            auto& cell=circuit.cells[i];
            auto& type=d.tiles[t].type->name;
            bool left=slot<4;
            string bel(1,"ABCD"[slot%4]);
            string clb=type.substr(0,5);
            string wire=clb+"_"+(left?(clb=="CLBLM"?"M":"LL"):"L")+"_";
            string slice=left?(clb=="CLBLM"?"SLICEM_X0.":"SLICEL_X0."):"SLICEL_X1.";
            drive(cell.id,d.pin(t,wire+bel+(cell.ff?"Q":"")));
            for(unsigned j=0;j<cell.inputs.size();++j) sink(cell.inputs[j],d.pin(t,wire+bel+to_string(j+1)),false);
            if(cell.ff) {
                for(string key:{bel+"FFMUX.O6",bel+"FF.ZINI",bel+"FF.ZRST",string("NOCLKINV")}) d.set(t,slice+key);
                clocks.push_back(d.pin(t,wire+"CLK"));
            }
            luts.push_back({t,slice+bel+"LUT.INIT["});
            for(unsigned bit=0;bit<64;++bit) if((cell.truth>>bit)&1)
                d.set(t,slice+bel+"LUT.INIT["+(bit<10?"0":"")+to_string(bit)+"]");
            placement<<(cell.ff?"ff ":"lut ")<<d.tiles[t].name<<" "<<slot<<" "<<cell.id<<" "<<std::hex<<cell.truth<<std::dec<<"\n";
        }
    }
    // Recover each active truth table from its assigned configuration bits.
    // The verified route graph supplies connectivity and the resource map
    // supplies the physical RAM ports. Preserve the package port ordering.
    void verify_routes() const {
        // Decode the input selection at every used programmable destination.
        // Fail if a second enabled arc could drive the same track.
        auto active=[&](Id feature) {
            auto& tile=d.tiles.at(feature>>12);
            const auto& sw=tile.type->switches.at(feature&4095);
            const auto& pattern=tile.type->bits.at(sw.key);
            if(pattern.empty()) throw runtime_error("empty switch encoding");
            for(int bit:pattern) {
                unsigned pos=std::abs(bit)-1;
                auto word=d.frames.at(tile.base+pos/4096).at(tile.offset+(pos%4096)/32);
                if(bool((word>>(pos%32))&1)!=(bit>0)) return false;
            }
            return true;
        };
        for(auto [dst,a]:switches) {
            auto desired=d.graph.arcs[a];
            if(!active(desired.feature)) throw runtime_error("disabled switch on routed path");
            for(Id i=d.graph.start[dst];i<d.graph.start[dst+1];++i) {
                auto other=d.graph.arcs[i];
                if(other.src!=desired.src && active(other.feature))
                    throw runtime_error("ambiguous input on track "+to_string(dst));
            }
        }
        std::cerr<<switches.size()<<" programmed routing selections verified\n";
    }
    void recover(const string& out) {
        for(unsigned i=0;i<luts.size();++i) {
            auto& site=luts[i];
            auto& cell=circuit.cells[i];
            auto& t=d.tiles[site.tile];
            uint64_t value=0;
            for(unsigned b=0;b<64;++b) {
                auto& bits=t.type->bits.at(site.key+(b<10?"0":"")+to_string(b)+"]");
                if(bits.size()!=1 || bits[0]<1) throw runtime_error("invalid LUT location");
                auto coord=bits[0]-1;
                auto word=d.frames.at(t.base+coord/4096).at(t.offset+(coord%4096)/32);
                value|=uint64_t((word>>(coord%32))&1)<<b;
            }
            if(value!=cell.truth) throw runtime_error("LUT verification failed");
            if(!cell.ff) g.nodes[cell.id].truth=value;
            else if(packed.count(cell.id)) g.nodes[packed.at(cell.id)].truth=value;
        }
        g.banks=physical_banks;
        g.outputs.resize(g.labels.size());
        std::ofstream file(out+"/configured.net");
        file.exceptions(std::ios::badbit|std::ios::failbit);
        file<<g.dump();
        file.close();
    }
    void wire(const string& out) {
        vector<Tree> nets;
        std::ofstream report(out+"/wires.route");
        report.exceptions(std::ios::badbit|std::ios::failbit);
        for(auto& [id,loads_for_net]:loads) {
            if(!sources.count(id)) throw runtime_error("missing driver "+to_string(id));
            auto root=sources.at(id);
            nets.push_back({root,loads_for_net,{}});
            report<<"net "<<id<<" "<<root;
            for(Id pin:loads_for_net) report<<" "<<pin;
            report<<"\n";
        }
        placement.close();
        report.flush();
        route(d.graph,nets);
        for(auto& n:nets) for(auto st:n.path) {
            auto arc=d.graph.arcs[st.arc];
            auto& t=d.tiles[arc.feature>>12];
            report<<n.root<<" "<<arc.src<<" "<<st.dst<<" "<<t.name<<"."
                  <<t.type->switches[arc.feature&4095].key<<"\n";
            switches.push_back(st);
            d.apply(arc.feature);
        }
        report.close();
    }
};
}
void implement(Device& d,fpga::Netlist& g,const string& constraints,const string& out,const string& binary) {
    Mapping m(d,g,out);
    m.io(constraints);m.memories();m.logic();m.clock_tree();m.wire(out);
    d.image(binary,out);
    m.verify_routes();
    m.recover(out);
}
}
