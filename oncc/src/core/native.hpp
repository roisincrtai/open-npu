#pragma once
#include "lowering.hpp"
#include <string>
#include <sstream>

namespace oncc {
struct Target {
    bool arm, darwin;
    std::string symbol() const { return darwin ? "_oncc_launch" : "oncc_launch"; }
};
inline Target target(const std::string& name) {
    if(name=="aarch64-linux") return {true,false};
    if(name=="x86_64-linux") return {false,false};
    if(name=="arm64-macos") return {true,true};
    if(name=="x86_64-macos") return {false,true};
    if(!name.empty()) throw std::invalid_argument("unsupported target "+name);
#if defined(__aarch64__)
    constexpr bool arm=true;
#elif defined(__x86_64__)
    constexpr bool arm=false;
#else
    throw std::invalid_argument("unknown CPU, specify --target");
    constexpr bool arm=false;
#endif
#if defined(__APPLE__)
    return {arm,true};
#elif defined(__linux__)
    return {arm,false};
#else
    throw std::invalid_argument("unknown host, specify --target");
#endif
}

// Serialize explicitly so a cross-target build never depends on host layout.
struct Bytes : std::vector<uint8_t> {
    void little(uint64_t value,unsigned n=4) {
        for(unsigned i=0;i<n;++i) push_back(uint8_t(value>>(8*i)));
    }
    void fixed(const std::string& s,size_t width) {
        if(s.size()>width) throw std::logic_error("field overflow");
        insert(end(),s.begin(),s.end());
        resize(size()+width-s.size());
    }
    void align(size_t n) { while(size()%n) push_back(0); }
};
inline Bytes queue_bytes(const Program& p) {
    Bytes out;
    for(const auto& row:p.commands) for(auto word:row) out.little(word);
    return out;
}

// Commands follow the tail call in the same section. All branches and
// references are local, so no linker relocations or absolute pointers.
struct Code {
    Bytes bytes;
    std::ostringstream listing;
    unsigned instructions=0;
    explicit Code(Target t) {
        listing<<".text\n.p2align 2\n.globl "<<t.symbol()<<"\n";
        if(!t.darwin) listing<<".type oncc_launch, %function\n";
        listing<<t.symbol()<<":\n";
    }
    void finish(const Program& p,Target t) {
        instructions=bytes.size();
        if(!t.darwin) listing<<".size oncc_launch, .-oncc_launch\n";
        listing<<".balign 4, 0\nLcommands:\n";
        bytes.align(4);
        for(const auto& row:p.commands) for(auto word:row) {
            listing<<"  .long "<<word<<"\n";
            bytes.little(word);
        }
        if(!t.darwin) listing<<".section .note.GNU-stack,\"\",%progbits\n";
    }
};
Code arm64(const Program&,Target);
Code x86_64(const Program&,Target);
Bytes elf(const Code&,Target);
Bytes macho(const Code&,Target);
}
