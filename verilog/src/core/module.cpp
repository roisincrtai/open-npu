#include "module.hpp"
#include <fstream>
#include <regex>
#include <sstream>

namespace hdl {
Module::Module(const string& path, bool object):native(object) {
    name = path.substr(path.find_last_of('/')+1);
    name = name.substr(0,name.find_last_of('.'));
    std::ifstream in(path);
    if (!in) throw std::runtime_error("cannot open " + path);
    // Object-like macros persist across the ordered compilation unit.
    static std::map<string,std::vector<string>> macros;
    unsigned number = 0;
    try {
        for (string line; getline(in,line);) {
            ++number;
            line = line.substr(0, line.find("//"));
            auto start = line.find_first_not_of(" \t\r");
            if(start==string::npos) continue;
            line=line.substr(start,line.find_last_not_of(" \t\r")-start+1);
            if(line.rfind("`define ",0)==0) {
                std::istringstream definition(line.substr(8));
                string key;
                if(!(definition>>key) || !std::regex_match(key,std::regex("[A-Za-z_]\\w*")))
                    throw std::invalid_argument("invalid macro");
                auto& body=macros[key];
                body.clear();
                getline(definition,line);
                for(;;) {
                    bool more=!line.empty() && line.back()=='\\';
                    if(more) line.pop_back();
                    if(line.find_first_not_of(" \t\r")!=string::npos) body.push_back(line);
                    if(!more) break;
                    if(!getline(in,line)) throw std::invalid_argument("unterminated macro");
                    ++number;
                }
            } else if(line.front()=='`') {
                if(!macros.count(line.substr(1))) throw std::invalid_argument("undefined macro "+line);
                for(auto& text:macros.at(line.substr(1))) source(text);
            } else source(line);
        }
        if (phase != done) throw std::invalid_argument("incomplete module");
        if (library.count(name)) throw std::invalid_argument("duplicate module "+name);
        ir.name=name;
        ir.nets=nets;
        auto& ports_for_module=library[name];
        for (const auto& [id,net]:nets)
            if (net.kind.find(' ')!=string::npos) ports_for_module[id]=net;
    } catch (const std::exception& e) {
        throw std::runtime_error(path + ":" + std::to_string(number) + ": " + e.what());
    }
}

void Module::assign(const string& target, const string& value) {
    const auto& net = nets.at(target);
    if (net.kind != "wire" && net.kind != "output wire")
        throw std::invalid_argument("invalid wire " + target);
    ir.equations.emplace_back(target,value);
    comb.push_back(netref(target) + " = (" + expression(value) + ") & " + mask(net.width) + ";");
    driven.insert(target);
}

void Module::parse(string line) {
    static const std::regex decl(R"((input wire|output wire|output logic|logic|wire) (?:\[([0-9]+):0\] )?([A-Za-z_]\w*)(?: \[0:([0-9]+)\])?(?: = (.*))?)");
    static const std::regex write(R"(if \((.*)\) ([A-Za-z_]\w*)(?:\[(.+)\])? <= (.+);)");
    static const std::regex connect(R"(assign ([A-Za-z_]\w*) = (.*);)");
    std::smatch m;
    if (phase == header) {
        static const std::regex start(R"(module ([A-Za-z_]\w*) *\()");
        if (regex_match(line,m,start)) { name=m[1]; phase=ports; return; }
    }
    if (phase == ports && line == ");") { phase = logic; return; }
    if (phase == logic && line == "always_ff @(posedge clk) begin") { phase = clocked; return; }
    if (phase == clocked && line == "end") { phase = closed; return; }
    if ((phase == closed || phase == logic) && line == "endmodule") { phase = done; return; }
    if (phase == logic && regex_match(line,m,connect)) { assign(m[1], m[2]); return; }
    static const std::regex instance(R"((\w+) (\w+) *\((\..*)\);)");
    if (phase==logic && regex_match(line,m,instance)) {
        instantiate(m[1],m[2],m[3]); return;
    }
    if (phase == ports || phase == logic) {
        if (phase == logic && line.back() != ';') throw std::invalid_argument("expected ;");
        if (line.back()==';' || line.back()==',') line.pop_back();
        if (regex_match(line,m,decl)) {
            string kind=m[1], id=m[3];
            unsigned width = m[2].matched ? std::stoul(m[2])+1 : 1;
            unsigned depth = m[4].matched ? std::stoul(m[4])+1 : 0;
            if (width > 64 || !width || nets.count(id) ||
                ((phase == ports) != (kind.find(' ') != string::npos)))
                throw std::invalid_argument("invalid declaration " + id);
            nets[id] = {width,depth,kind};
            if (m[5].matched) assign(id,m[5]);
            return;
        }
    }
    if (phase == clocked && regex_match(line,m,write)) {
        string id=m[2], suffix=std::to_string(commit.size());
        const auto& net=nets.at(id);
        if ((net.kind!="logic" && net.kind!="output logic") || !!net.depth != m[3].matched)
            throw std::invalid_argument("invalid clock target " + id);
        ir.writes.push_back({m[1],id,m[3],m[4]});
        auto flag = "en"+suffix;
        sample.push_back("bool "+flag+" = "+expression(m[1])+";");
        string word=native?"uint64_t ":"auto ";
        sample.push_back(word+"d"+suffix+" = "+flag+" ? ("+expression(m[4])+") & "+mask(net.width)+" : 0u;");
        if (net.depth) {
            sample.push_back(word+"a"+suffix+" = "+flag+" ? ("+expression(m[3])+") : 0u;");
            id = native ? netref(id)+"[rtl_index(a"+suffix+","+std::to_string(net.depth)+")]" : netref(id)+".at(a"+suffix+")";
        } else id=netref(id);
        commit.push_back("if ("+flag+") "+id+" = d"+suffix+";");
        return;
    }
    throw std::invalid_argument("unsupported statement " + line);
}

string Module::emit() const {
    if(native) return emit_native();
    std::ostringstream out;
    out << "#include <array>\n#include <cstdint>\n#include <stdexcept>\nstruct " << name << " {\n";
    for (const auto& [id,net] : nets) {
        string type = net.width > 32 ? "uint64_t" : "uint32_t";
        if (net.depth) type = "std::array<"+type+","+std::to_string(net.depth)+">";
        out << "    " << type << " " << id << "{};\n";
    }
    for (const auto& [id,type]:instances) out << "    " << type << " " << id << "{};\n";
    out << "    void eval() {\n";
    if (!feedback.empty()) {
        out << "        for (unsigned settle=0;;++settle) {\n";
        for (auto& id:feedback) out << "        auto prev_" << id << " = " << netref(id) << ";\n";
    }
    for (const auto& line : comb) out << "        " << line << "\n";
    if (!feedback.empty()) {
        out << "        if (true";
        for (auto& id:feedback) out << " && prev_" << id << "==" << netref(id);
        out << ") break;\n        if (settle>" << comb.size()
            << ") throw std::runtime_error(\"unstable combinational feedback\");\n        }\n";
    }
    out << "    }\n    void edge() {\n";
    for (const auto& line : sample) out << "        " << line << "\n";
    for (const auto& line : commit) out << "        " << line << "\n";
    out << "    }\n};\n";
    return out.str();
}
}
