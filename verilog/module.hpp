#pragma once
#include <map>
#include <string>
#include <vector>

namespace hdl {
using std::string;
struct Net {
    unsigned width, depth;
    string kind;
};

class Module {
    std::map<string, Net> nets;
    std::vector<string> comb, sample, commit;
    string name;
    enum Phase { header, ports, logic, clocked, closed, done } phase = header;
    string expression(string text) const;
    void parse(string line);
    void assign(const string& target, const string& value);
public:
    explicit Module(const string& path);
    string emit() const;
};
inline string mask(unsigned width) {
    return width == 64 ? "~0ull" : std::to_string((1ull << width)-1) + (width > 32 ? "ull" : "u");
}
}
