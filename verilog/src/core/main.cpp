#include "module.hpp"
#include <iostream>

int main(int argc, char** argv) {
    if (argc < 2) { std::cerr << "usage: npu-vlog MODULE.sv ...\n"; return 2; }
    try {
        std::cout << "#pragma once\n";
        for (int i=1; i<argc; ++i) std::cout << hdl::Module(argv[i]).emit();
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
