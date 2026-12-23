#include "module.hpp"
#include <iostream>

int main(int argc, char** argv) {
    const bool native=argc>1 && std::string(argv[1])=="--native";
    int first=native?2:1;
    if(argc<=first) { std::cerr<<"usage: npu-vlog [--native] MODULE.sv ...\n"; return 2; }
    try {
        if(native) std::cout<<R"(#include <stdint.h>
#include <stdbool.h>
#ifdef __cplusplus
extern "C" {
#endif
#ifdef RTL_IMPLEMENTATION
#ifdef __cplusplus
#error Compile the native object separately
#endif
static inline unsigned rtl_index(uint64_t index,unsigned depth) {
    if(index>=depth) __builtin_trap();
    return (unsigned)index;
}
#endif
)";
        else std::cout<<"#pragma once\n";
        for(int i=first;i<argc;++i) std::cout<<hdl::Module(argv[i],native).emit();
        if(native) std::cout<<"#ifdef __cplusplus\n}\n#endif\n";
    } catch(const std::exception& error) {
        std::cerr<<error.what()<<'\n';
        return 1;
    }
}
