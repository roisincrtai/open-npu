#include "device.hpp"
#include "json.hpp"

namespace series7 {
static bool begins(const string& s,const string& prefix){return s.rfind(prefix,0)==0;}
static void read_type(Type& t,const string& dir) {
    string lower=t.name;
    for(char& c:lower) c=std::tolower(c);
    for(string kind:{"ppips_","segbits_"}) {
        std::ifstream in(dir+"/"+kind+lower+".db");
        string line;
        while(getline(in,line)) {
            std::istringstream row(line);
            string key,item;
            if(!(row>>key) || !begins(key,t.name+".")) continue;
            key=key.substr(t.name.size()+1);
            auto dot=key.find('.');
            string dst=key.substr(0,dot),src=key.substr(dot+1);
            if(kind=="ppips_") {
                row>>item;
                if(item=="default" && src=="VCC_WIRE" && begins(dst,"IMUX"))
                    t.default_high.push_back(dst);
                if(item=="always") t.switches.push_back({t.wire(dst),t.wire(src),{}});
                continue;
            }
            auto& bits=t.bits[key];
            while(row>>item) {
                bool off=item.front()=='!';
                auto sep=item.find('_');
                if(sep==string::npos) throw runtime_error("invalid feature "+key);
                int column=std::stoi(item.substr(off,sep-off)),pos=std::stoi(item.substr(sep+1));
                bits.push_back((off?-1:1)*(column*4096+pos+1));
            }
            if(dot==string::npos || key.find('.',dot+1)!=string::npos) continue;
            bool route=begins(t.name,"INT_") ||
                (begins(t.name,"BRAM_") && (begins(src,"BRAM_IMUX_") || begins(src,"BRAM_R_IMUX_"))) ||
                (begins(t.name,"HCLK_") && begins(dst,"HCLK_LEAF_")) ||
                (begins(t.name,"CLK_HROW_") && begins(dst,"CLK_HROW_CK_MUX_OUT_") && src=="CLK_HROW_R_CK_GCLK0") ||
                (t.name=="CLK_BUFG_REBUF" && begins(dst,"CLK_BUFG_REBUF_R_CK_GCLK0_")) ||
                (t.name=="CLK_BUFG_BOT_R" && dst=="CLK_BUFG_BUFGCTRL0_I0" && begins(src,"CLK_BUFG_IMUX"));
            if(route) t.switches.push_back({t.wire(dst),t.wire(src),key});
        }
    }
    if(t.switches.size()>4096) throw runtime_error("switch index overflow "+t.name);
}

Device::Device(const string& dir) {
    auto part=Json::read(dir+"/part.json");
    idcode=part["idcode"].number();
    for(auto& [half,h]:part["global_clock_regions"].dict)
        for(auto& [row,r]:h["rows"].dict)
            for(auto& [bus,b]:r["configuration_buses"].dict)
                for(auto& [col,c]:b["configuration_columns"].dict) {
                    unsigned addr=((bus=="BLOCK_RAM")<<23)|((half=="bottom")<<22)|
                        (std::stoul(row)<<17)|(std::stoul(col)<<7);
                    for(int i=0;i<c["frame_count"].number();++i) frames[addr+i]={};
                }
    auto grid=Json::read(dir+"/tilegrid.json");
    for(auto& [name,j]:grid.dict) {
        auto& t=types[j["type"].value];
        t.name=j["type"].value;
        Tile tile{};
        tile.name=name;
        tile.type=&t;
        tile.pos={j["grid_x"].number(),j["grid_y"].number()};
        if(j["bits"].dict.count("CLB_IO_CLK")) {
            auto& bits=j["bits"]["CLB_IO_CLK"];
            tile.base=bits["baseaddr"].number();
            tile.offset=bits["offset"].number();
            tile.words=bits["words"].number();
            tile.frames=bits["frames"].number();
        }
        tile.blocked=!j["prohibited_sites"].list.empty();
        for(auto& [site,_]:j["sites"].dict) tile.sites.push_back(site);
        by_name[name]=tiles.size();
        xy[{tile.pos.x,tile.pos.y}]=tiles.size();
        tiles.push_back(tile);
    }
    if(tiles.empty() || tiles.size()>=1u<<20 || frames.empty()) throw runtime_error("invalid grid");
    for(auto& [name,t]:types) read_type(t,dir);
    std::ifstream pins(dir+"/package_pins.csv");
    for(string line;getline(pins,line);) {
        std::replace(line.begin(),line.end(),',',' ');
        string pad,bank,site,tile;
        std::istringstream row(line);
        row>>pad>>bank>>site>>tile;
        if(!begins(site,"IOB_")) continue;
        unsigned y=std::stoul(site.substr(site.find('Y')+1));
        pads.emplace(pad,std::make_pair(by_name.at(tile),y%2));
    }
}

Id Device::pin(Id tile,const string& name) const {
    const auto& t=tiles.at(tile);
    auto p=t.type->pins.find(name);
    if(p==t.type->pins.end()) throw runtime_error("unknown wire "+t.name+"."+name);
    return wires.at(t.first+p->second);
}

void Device::connect(const string& dir) {
    struct Link {int dx,dy;Type* dest;vector<std::pair<Id,Id>> pairs;};
    std::map<Type*,vector<Link>> links;
    auto conn=Json::read(dir+"/tileconn.json");
    for(auto& j:conn.list) {
        auto& a=types.at(j["tile_types"][0].value);
        auto& b=types.at(j["tile_types"][1].value);
        Link link{j["grid_deltas"][0].number(),j["grid_deltas"][1].number(),&b,{}};
        for(auto& pair:j["wire_pairs"].list)
            link.pairs.emplace_back(a.wire(pair[0].value),b.wire(pair[1].value));
        links[&a].push_back(std::move(link));
    }
    size_t size=0;
    for(auto& t:tiles) {t.first=size;size+=t.type->pins.size();}
    wires.resize(size);
    std::iota(wires.begin(),wires.end(),0);
    auto find=[&](Id a) {
        while(a!=wires[a]) {wires[a]=wires[wires[a]];a=wires[a];}
        return a;
    };
    auto join=[&](Id a,Id b) {
        a=find(a);b=find(b);
        wires[std::max(a,b)]=std::min(a,b);
    };
    for(auto& tile:tiles) {
        for(auto& link:links[tile.type]) {
            auto at=xy.find({tile.pos.x+link.dx,tile.pos.y+link.dy});
            if(at==xy.end()) continue;
            auto& peer=tiles[at->second];
            if(peer.type!=link.dest) continue;
            for(auto [a,b]:link.pairs) join(tile.first+a,peer.first+b);
        }
        for(auto& p:tile.type->switches)
            if(p.key.empty()) join(tile.first+p.src,tile.first+p.dst);
    }
    // Compress the fixed interconnect, then build reverse adjacency lists.
    for(Id i=0;i<size;++i) wires[i]=find(i);
    for(auto& t:tiles) for(Id i=t.first;i<t.first+t.type->pins.size();++i) {
        if(wires[i]==i) {
            wires[i]=graph.pos.size();
            graph.pos.push_back(t.pos);
        } else wires[i]=wires[wires[i]];
    }
    graph.start.resize(graph.pos.size()+1);
    auto each=[&](auto fn) {
        for(Id i=0;i<tiles.size();++i) {
            auto& t=tiles[i];
            auto& sw=t.type->switches;
            if(!t.frames) continue;
            for(Id j=0;j<sw.size();++j) if(!sw[j].key.empty()) {
                Id src=wires[t.first+sw[j].src],dst=wires[t.first+sw[j].dst];
                if(src!=dst) fn(dst,src,(i<<12)|j);
            }
        }
    };
    each([&](Id dst,Id,Id){++graph.start[dst];});
    std::partial_sum(graph.start.begin(),graph.start.end(),graph.start.begin());
    graph.arcs.resize(graph.start.back());
    each([&](Id dst,Id src,Id key){graph.arcs[--graph.start[dst]]={src,key};});
    std::cerr<<tiles.size()<<" tiles, "<<graph.pos.size()<<" tracks, "<<graph.arcs.size()<<" programmable arcs\n";
}

void Device::set(Id tile,const string& key) {
    auto& t=tiles.at(tile);
    if(!t.type->bits.count(key)) throw runtime_error("unmapped feature "+t.name+"."+key);
    selected.emplace(tile,key);
}
void Device::apply(Id feature) {
    Id tile=feature>>12;
    auto& t=tiles[tile];
    auto& pip=t.type->switches[feature&4095];
    set(tile,pip.key);
    if(begins(t.type->name,"CLK_HROW_")) {
        set(tile,"CLK_HROW_R_CK_GCLK0_ACTIVE");
        auto key=pip.key.substr(string("CLK_HROW_CK_MUX_OUT_").size());
        string site="BUFHCE.BUFHCE_X"+string(key[0]=='L'?"0":"1")+"Y"+to_string(std::stoi(key.substr(1)));
        set(tile,site+".IN_USE");
        set(tile,site+".ZINV_CE");
    }
    // Rebuffer enables control propagation across adjacent clock regions.
    if(t.type->name=="CLK_BUFG_REBUF") {
        set(tile,"GCLK0_ENABLE_ABOVE");set(tile,"GCLK0_ENABLE_BELOW");
    }
}
}
