#pragma once
#include <set>
#include <map>
#include <string>
#include <vector>

namespace hdl {
using std::string;
struct Net {
    unsigned width, depth;
    string kind;
};

// Preserve the parsed hardware alongside the simulator lowering. Synthesis
// consumes the original operands and named connections, never generated C++.
struct Write {
    string guard, target, index, value;
};
struct Component {
    string type;
    std::map<string,string> ports;
};
struct Circuit {
    string name;
    std::map<string, Net> nets;
    std::vector<std::pair<string,string>> equations;
    std::vector<Write> writes;
    std::map<string,Component> children;
};

class Module {
    Circuit ir;
    bool native;
    string netref(const string& id) const {return native ? "s->"+id : "this->"+id;}
    string emit_native() const;
    std::map<string, Net> nets;
    std::vector<string> comb, sample, commit;
    string name,port_prefix,pending_instance;
    std::set<string> driven, feedback;
    void read_net(const string& id) {
        const auto& net=nets.at(id);
        if (!driven.count(id) && (net.kind=="wire" || net.kind=="output wire"))
            feedback.insert(id);
    }
    void source(string);
    using Interface = std::map<string,Net>;
    static inline std::map<string,Interface> library;
    std::map<string,string> instances;
    void instantiate(const string&,const string&,string);
    enum Phase { header, ports, logic, clocked, closed, done } phase = header;
    string expression(string text);
    void parse(string line);
    void assign(const string& target, const string& value);
public:
    explicit Module(const string& path, bool native=false);
    string emit() const;
    const Circuit& circuit() const { return ir; }
};
inline string mask(unsigned width) {
    return width == 64 ? "~0ull" : std::to_string((1ull << width)-1) + (width > 32 ? "ull" : "u");
}
}
