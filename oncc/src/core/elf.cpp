#include "native.hpp"

namespace oncc {
Bytes elf(const Code& c,Target t) {
    Bytes out, strings;
    auto name=[&](const std::string& str) {
        auto offset=strings.size();
        strings.fixed(str,str.size()+1);
        return unsigned(offset);
    };
    name("");
    unsigned text=name(".text"), sym=name(".symtab"), str=name(".strtab");
    unsigned stack=name(".note.GNU-stack"), launch=name(t.symbol());
    unsigned code=name("$x"), data=name("$d");
    auto u16=[&](uint16_t n){out.little(n,2);};
    auto u32=[&](uint32_t n){out.little(n);};
    auto u64=[&](uint64_t n){out.little(n,8);};
    unsigned first_global=t.arm?3:1;
    unsigned sym_offset=(64+c.bytes.size()+7)&~7u;
    unsigned sym_bytes=(first_global+1)*24;
    unsigned str_offset=sym_offset+sym_bytes;
    unsigned sections=(str_offset+strings.size()+7)&~7u;
    // ELF64 little-endian ET_REL, with a shared section/symbol string table.
    out.fixed("\177ELF\002\001\001",16);
    u16(1); u16(t.arm?183:62); u32(1);
    u64(0); u64(0); u64(sections); u32(0);
    u16(64); u16(0); u16(0); u16(64); u16(5); u16(3);
    out.insert(out.end(),c.bytes.begin(),c.bytes.end());
    out.align(8);
    auto symbol=[&](unsigned id,unsigned info,unsigned offset,unsigned size) {
        u32(id); out.little(info,1); out.little(0,1); u16(1); u64(offset); u64(size);
    };
    out.fixed("",24);
    if(t.arm) {
        symbol(code,0,0,0);
        symbol(data,0,c.instructions,0);
    }
    symbol(launch,0x12,0,c.instructions);
    out.insert(out.end(),strings.begin(),strings.end());
    out.align(8);
    if(out.size()!=sections) throw std::logic_error("ELF section offset");
    auto section=[&](unsigned id,unsigned type,unsigned flags,unsigned offset,unsigned size,
                     unsigned link,unsigned info,unsigned align,unsigned entry) {
        u32(id); u32(type); u64(flags); u64(0); u64(offset); u64(size);
        u32(link); u32(info); u64(align); u64(entry);
    };
    out.fixed("",64);
    section(text,1,6,64,c.bytes.size(),0,0,4,0);
    section(sym,2,0,sym_offset,sym_bytes,3,first_global,8,24);
    section(str,3,0,str_offset,strings.size(),0,0,1,0);
    section(stack,1,0,sections,0,0,0,1,0);
    return out;
}
}
