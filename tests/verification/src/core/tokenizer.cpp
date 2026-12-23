// Read the ASCII subset needed for this fixture from the pinned byte BPE.
#include <fstream>
#include <iostream>
#include <sstream>
#include <vector>
#include <cassert>
#include <climits>
std::string read(const std::string& path) {
    std::ifstream in("submodules/miira-llm/share/"+path);
    assert(in);
    std::ostringstream out;
    out<<in.rdbuf();
    return out.str();
}
std::string bytes(std::string s) {
    std::string out="[";
    for(unsigned char c:s) out+=std::to_string(c)+",";
    out.back()=']';
    return out;
}
int main() {
    auto config=read("config/default/config_miira.yaml");
    std::istringstream input(config.substr(config.find("\nmiira-xs:\n")+11));
    for(std::string value:{"10","512","2048","1024","32","16","2","cauchy","hyperbolic"}) {
        std::string key,actual;
        input>>key>>actual;
        assert(value==actual);
    }
    auto json=read("tokenizer/pretrained/tokenizer-bpe-qwen-3_5/bpe.json");
    std::vector<std::string> tokens{"O","p","e","n","N","P","U"};
    while(tokens.size()>1) {
        size_t first=std::string::npos, at=0;
        for(size_t i=1;i<tokens.size();++i) {
            auto pos=json.find("["+bytes(tokens[i-1])+","+bytes(tokens[i])+"]",json.find("\"merges\":"));
            if(pos<first) {first=pos;at=i;}
        }
        if(!at) break;
        tokens[at-1]+=tokens[at];
        tokens.erase(tokens.begin()+at);
    }
    assert(tokens==std::vector<std::string>({"Open","N","PU"}));
    for(size_t i=0;i<tokens.size();++i) {
        auto key="\""+tokens[i]+"\":";
        auto id=std::stoi(json.substr(json.find(key)+key.size(),8));
        assert(id==std::vector<int>({4841,45,6126})[i]);
    }
    std::cout<<"PASS pinned tokenizer and XS shape\n";
}
