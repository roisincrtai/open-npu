// Read target files as bytes so these checks also work on cross builds.
#include <cassert>
#include <cstdint>
#include <fstream>
#include <iostream>
#include <vector>
#include <algorithm>
#include <string>

struct File {
    std::vector<uint8_t> data;
    explicit File(const std::string& path) {
        std::ifstream f(path,std::ios::binary);
        data.assign(std::istreambuf_iterator<char>(f),{});
        assert(!data.empty());
    }
    uint64_t get(size_t at,unsigned length=4) const {
        uint64_t word=0;
        for(unsigned i=0;i<length;++i) word|=uint64_t(data.at(at+i))<<(8*i);
        return word;
    }
    void name(size_t at,std::string value) const {
        for(auto ch:value) assert(data.at(at++)==uint8_t(ch));
        assert(data.at(at)==0);
    }
};
int main() {
    File queue("build/projection.queue");
    assert(queue.data.size()==160);
    for(std::string target:{"arm64-macos","x86_64-macos","aarch64-linux","x86_64-linux"}) {
        File f("build/"+target+".o");
        bool arm=target.front()=='a', apple=target.find("macos")!=std::string::npos;
        size_t text, size;
        if(apple) {
            assert(f.get(0)==0xfeedfacf && f.get(4)==(arm?0x0100000c:0x01000007));
            assert(f.get(12)==1 && f.get(16)==4);
            f.name(104,"__text");
            text=f.get(152); size=f.get(144,8);
            assert(text==32+f.get(20) && !f.get(164));
            assert(f.get(208)==2 && f.get(220)==1);
            auto sym=f.get(216);
            assert(f.get(sym+4,2)==0x010f && !f.get(sym+8,8));
            f.name(f.get(224)+f.get(sym),"_oncc_launch");
        } else {
            assert(f.get(0)==0x464c457f && f.get(16,2)==1 && f.get(18,2)==(arm?183:62));
            auto sh=f.get(40,8);
            assert(f.get(60,2)==5 && f.get(62,2)==3);
            auto section=[&](unsigned i){return sh+64*i;};
            auto strtab=f.get(section(3)+24,8);
            f.name(strtab+f.get(section(1)),".text");
            text=f.get(section(1)+24,8); size=f.get(section(1)+32,8);
            auto sym=f.get(section(2)+24,8)+24*f.get(section(2)+44);
            f.name(strtab+f.get(sym),"oncc_launch");
            assert(f.get(sym+4,4)==0x10012 && f.get(sym+8,8)==0);
            f.name(strtab+f.get(section(4)),".note.GNU-stack");
            assert(f.get(section(4)+8,8)==0);
        }
        auto payload=text+size-queue.data.size();
        assert(text+size<=f.data.size() && payload%4==0);
        assert(std::equal(queue.data.begin(),queue.data.end(),f.data.begin()+payload));
        if(arm) {
            assert(f.get(text)==0xb4000140 && f.get(text+36)==0xd61f0200);
            assert(text+32+(f.get(text+32)>>5&0x7ffff)*4==payload);
        } else {
            assert(f.get(text)==0xfa1e0ff3 && f.get(text+14,2)==0xfe81);
            assert(f.get(text+16)==16 && f.get(text+45,2)==0xe0ff);
            assert(text+35+f.get(text+31)==payload);
            for(unsigned pc:{7,12,20}) assert(pc+2+f.get(text+pc+1,1)==47);
        }
        std::cout<<"PASS "<<target<<" object layout, symbol, PC-relative queue and branch encoding\n";
    }
}
