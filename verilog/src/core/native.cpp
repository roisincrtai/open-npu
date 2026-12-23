#include "module.hpp"
#include <sstream>

namespace hdl {
// Lower the same combinational, sample and commit lists to a freestanding
// translation unit. Only the generated port/state declarations cross the ABI.
string Module::emit_native() const {
    std::ostringstream out;
    const string type="rtl_"+name;
    out<<"typedef struct "<<type<<" {\n";
    for(const auto& [id,net]:nets) {
        out<<"    "<<(net.width>32?"uint64_t ":"uint32_t ")<<id;
        if(net.depth) out<<'['<<net.depth<<']';
        out<<";\n";
    }
    for(const auto& [id,child]:instances) out<<"    rtl_"<<child<<" "<<id<<";\n";
    out<<"} "<<type<<";\n";
    const string eval="void "+type+"_eval("+type+" *s)";
    const string edge="void "+type+"_edge("+type+" *s)";
    out<<eval<<";\n"<<edge<<";\n#ifdef RTL_IMPLEMENTATION\n"<<eval<<" {\n";
    if(!feedback.empty()) {
        out<<"    for(unsigned pass=0;;++pass) {\n";
        for(const auto& id:feedback) out<<"    uint64_t prev_"<<id<<" = s->"<<id<<";\n";
    }
    for(const auto& stmt:comb) out<<"    "<<stmt<<"\n";
    if(!feedback.empty()) {
        out<<"    if (1";
        for(const auto& id:feedback) out<<" && prev_"<<id<<"==s->"<<id;
        out<<") break;\n    if(pass>"<<comb.size()<<") __builtin_trap();\n    }\n";
    }
    out<<"}\n"<<edge<<" {\n";
    for(const auto& stmt:sample) out<<"    "<<stmt<<"\n";
    for(const auto& stmt:commit) out<<"    "<<stmt<<"\n";
    out<<"}\n#endif\n";
    return out.str();
}
}
