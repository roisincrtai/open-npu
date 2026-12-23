#include "module.hpp"
#include <regex>
#include <stdexcept>

namespace hdl {
// Only unsigned operations are part of this dialect. Parenthesize mixed
// precedence expressions. Array accesses are checked by the emulator.
string Module::expression(string text) {
    static const std::regex token(R"(\s*([0-9]+'[hdb][0-9a-fA-F]+|[0-9]+|[A-Za-z_]\w*|<<|>>|==|!=|<=|>=|&&|\|\||[()!~+*/%&|^?:<>\[\]-]))");
    static const std::regex select(R"(\[([0-9]+)(?::([0-9]+))?\])");
    string out;
    std::vector<unsigned> depths;
    while (!text.empty()) {
        std::smatch m;
        if (!regex_search(text, m, token, std::regex_constants::match_continuous))
            throw std::invalid_argument("unsupported expression " + text);
        string t = m[1];
        text = m.suffix();
        if (isdigit(t.front())) {
            auto pos = t.find('\'');
            unsigned bits = pos == string::npos ? 32 : std::stoul(t.substr(0,pos));
            string digits = pos == string::npos ? t : t.substr(pos+2);
            size_t end;
            auto n = std::stoull(digits, &end, pos == string::npos ? 10 : t[pos+1]=='h' ? 16 : t[pos+1]=='b' ? 2 : 10);
            if (!bits || bits>64 || (bits<64 && n >= (1ull<<bits)) || end != digits.size())
                throw std::invalid_argument("unsupported literal " + t);
            t = std::to_string(n) + (bits > 32 ? "ull" : "u");
        } else if (isalpha(t.front()) || t.front() == '_') {
            if (!nets.count(t)) throw std::invalid_argument("unknown net " + t);
            read_net(t);
            const auto& net = nets.at(t);
            if (net.depth) {
                if (text.empty() || text[0]!='[') throw std::invalid_argument("array index required");
                if(native) {
                    depths.push_back(net.depth);
                    t=netref(t)+"[rtl_index(";
                    text.erase(0,1);
                } else t = netref(t)+".at";
            } else if (!text.empty() && text[0]=='[') {
                if (!regex_search(text, m, select, std::regex_constants::match_continuous))
                    throw std::invalid_argument("constant bit range required");
                unsigned hi = std::stoul(m[1]), lo = m[2].matched ? std::stoul(m[2]) : hi;
                if (hi >= net.width || lo > hi) throw std::invalid_argument("out of range select");
                t = "((" + netref(t) + " >> " + std::to_string(lo) + ") & " + mask(hi-lo+1) + ")";
                text = m.suffix();
            } else t=netref(t);
        } else if (t=="[") t="(";
        else if (t=="]" && native) {
            if(depths.empty()) throw std::invalid_argument("unexpected ]");
            t=","+std::to_string(depths.back())+")]";
            depths.pop_back();
        } else if (t=="]") t=")";
        out += " " + t;
    }
    if (!depths.empty()) throw std::invalid_argument("missing ]");
    return out;
}
}
