#pragma once
#include "graph.hpp"
#include <sstream>

namespace series7 {
using namespace physical;
// Reader for the static grid, wire-pair and frame dictionaries. Keys and
// scalars are ASCII device identifiers, decimal integers or hex addresses.
struct Json {
    string value;
    std::map<string,Json> dict;
    vector<Json> list;
    const Json& operator[](const string& k) const {
        auto it=dict.find(k);
        if(it==dict.end()) throw runtime_error("missing database field "+k);
        return it->second;
    }
    const Json& operator[](unsigned k) const {return list.at(k);}
    int number() const {return std::stoi(value,nullptr,0);}
    static Json read(const string& path) {
        std::ifstream in(path);
        if(!in) throw runtime_error("cannot open "+path);
        std::ostringstream data;
        data<<in.rdbuf();
        string text=data.str();
        size_t i=0;
        auto next=[&](){while(i<text.size() && isspace((unsigned char)text[i])) ++i;return text.at(i);};
        auto take=[&](char c){if(next()!=c) return false; ++i;return true;};
        auto scalar=[&](){
            bool quoted=take('"');
            size_t start=i;
            if(quoted) {
                i=text.find('"',start);
                if(i==string::npos) throw runtime_error("bad string in "+path);
                return text.substr(start,i++-start);
            }
            while(i<text.size() && !isspace((unsigned char)text[i]) && string(",]}").find(text[i])==string::npos) ++i;
            if(i==start) throw runtime_error("bad scalar in "+path);
            return text.substr(start,i-start);
        };
        auto parse=[&](auto&& self,Json& dst,int depth)->void {
            if(depth>32) throw runtime_error("bad device dictionary");
            if(take('{')) {
                if(take('}')) return;
                do {
                    auto key=scalar();
                    if(!take(':') || dst.dict.count(key)) throw runtime_error("bad field "+key);
                    self(self,dst.dict[key],depth+1);
                } while(take(','));
                if(!take('}')) throw runtime_error("bad dictionary");
            } else if(take('[')) {
                if(take(']')) return;
                do {dst.list.emplace_back();self(self,dst.list.back(),depth+1);} while(take(','));
                if(!take(']')) throw runtime_error("bad list");
            } else dst.value=scalar();
        };
        Json root;
        parse(parse,root,0);
        if(text.find_first_not_of(" \n\r\t",i)!=string::npos) throw runtime_error("trailing data "+path);
        return root;
    }
};
}
