#pragma once
#include "graph.hpp"
#include "netlist.hpp"
#include "timing.hpp"
#include <array>
#include <unordered_map>
namespace series7 {
using namespace physical;
struct Type {
    string name;
    std::unordered_map<string,Id> pins;
    std::map<string,vector<int>> bits;
    struct Pip {Id dst,src;string key;};
    vector<Pip> switches;
    vector<string> default_high;
    Id wire(const string& n) {return pins.emplace(n,pins.size()).first->second;}
};
struct Tile {
    string name;
    Type* type;
    Point pos;
    Id first=0,base=0,offset=0,words=0,frames=0;
    bool blocked=false;
    vector<string> sites;
};
struct Device {
    std::map<string,Type> types;
    vector<Tile> tiles;
    std::map<std::pair<int,int>,Id> xy;
    std::map<string,Id> by_name;
    std::map<string,std::pair<Id,unsigned>> pads;
    vector<Id> wires;
    Graph graph;
    std::map<Id,std::array<uint32_t,101>> frames;
    Id idcode;
    std::set<std::pair<Id,string>> selected;
    Device(const string& dir);
    void connect(const string& dir);
    Id pin(Id tile,const string& name) const;
    void set(Id tile,const string& key);
    void image(const string& binary,const string& report);
    void apply(Id feature);
    void verify(const string& file,bool compare=true);
};
fpga::Netlist extract(const Device&,const string& constraints,Timing* timing=nullptr);
void implement(Device&,fpga::Netlist&,const string& constraints,const string& out,const string& binary);
}
