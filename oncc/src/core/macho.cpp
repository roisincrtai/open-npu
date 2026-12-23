#include "native.hpp"

namespace oncc {
Bytes macho(const Code& c,Target t) {
    Bytes out;
    auto u32=[&](uint32_t n){out.little(n);};
    auto u64=[&](uint64_t n){out.little(n,8);};
    constexpr unsigned commands=152+24+24+80;
    constexpr unsigned text=32+commands;
    unsigned symbols=(text+c.bytes.size()+7)&~7u;
    Bytes strings;
    strings.push_back(0);
    strings.fixed(t.symbol(),t.symbol().size()+1);
    strings.align(8);
    // mach_header_64, MH_OBJECT. One unsplittable atom contains code and data.
    u32(0xfeedfacf); u32(t.arm?0x0100000c:0x01000007); u32(t.arm?0:3);
    u32(1); u32(4); u32(commands); u32(0); u32(0);
    // LC_SEGMENT_64 and section_64
    u32(0x19); u32(152); out.fixed("",16);
    u64(0); u64(c.bytes.size()); u64(text); u64(c.bytes.size());
    u32(7); u32(5); u32(1); u32(0);
    out.fixed("__text",16); out.fixed("__TEXT",16);
    u64(0); u64(c.bytes.size()); u32(text); u32(2);
    u32(0); u32(0); u32(0x400); // S_ATTR_SOME_INSTRUCTIONS
    u32(0); u32(0); u32(0);
    // LC_BUILD_VERSION for macOS 11+, LC_SYMTAB, LC_DYSYMTAB
    u32(0x32); u32(24); u32(1); u32(11<<16); u32(0); u32(0);
    u32(2); u32(24); u32(symbols); u32(1); u32(symbols+16); u32(strings.size());
    u32(11); u32(80);
    u32(0); u32(0); u32(0); u32(1); u32(1); u32(0);
    for(int i=0;i<12;++i) u32(0);
    if(out.size()!=text) throw std::logic_error("Mach-O command size");
    out.insert(out.end(),c.bytes.begin(),c.bytes.end());
    out.align(8);
    u32(1); out.little(0x0f,1); out.little(1,1); out.little(0,2); u64(0);
    out.insert(out.end(),strings.begin(),strings.end());
    return out;
}
}
