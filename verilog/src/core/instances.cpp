#include "module.hpp"
#include <regex>
#include <set>

namespace hdl {
void Module::instantiate(const string& type,const string& id,string ports_text) {
    if (!library.count(type)) throw std::invalid_argument("compile child module first: "+type);
    if (nets.count(id) || instances.count(id)) throw std::invalid_argument("duplicate instance "+id);
    const auto& child=library.at(type);
    static const std::regex binding(R"(\s*\.(\w+)\((\w+)\)\s*(,|$))");
    std::set<string> connected;
    std::vector<string> outputs,copies;
    while (!ports_text.empty()) {
        std::smatch m;
        if (!regex_search(ports_text,m,binding,std::regex_constants::match_continuous))
            throw std::invalid_argument("expected named net connection");
        string port=m[1], net=m[2];
        if (!child.count(port) || !nets.count(net) || !connected.insert(port).second)
            throw std::invalid_argument("bad connection "+id+"."+port+" to "+net);
        ir.children[id].type=type;
        ir.children[id].ports[port]=net;
        const auto& p=child.at(port);
        if (p.width!=nets.at(net).width || nets.at(net).depth)
            throw std::invalid_argument("port width mismatch "+id+"."+port);
        if (p.kind=="input wire") {
            read_net(net);
            comb.push_back(netref(id)+"."+port+" = "+netref(net)+";");
        }
        else {
            outputs.push_back(net);
            copies.push_back(netref(net)+" = "+netref(id)+"."+port+";");
        }
        ports_text=m.suffix();
    }
    if (child.size()!=connected.size()) throw std::invalid_argument("missing connection "+id);
    instances[id]=type;
    auto call=[&](string action) {
        return native ? "rtl_"+type+"_"+action+"(&"+netref(id)+");" : netref(id)+"."+action+"();";
    };
    comb.push_back(call("eval"));
    for (const auto& net:outputs) driven.insert(net);
    comb.insert(comb.end(),copies.begin(),copies.end());
    commit.push_back(call("edge"));
}
}
