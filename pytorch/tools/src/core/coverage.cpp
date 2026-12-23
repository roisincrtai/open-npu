#include "registry.hpp"
#include <iostream>
#include <filesystem>
#include <fstream>
#include <set>
int main(int argc,char** argv) try {
    if(argc!=3) throw std::invalid_argument("coverage LIBTORCH/include/ATen/ops REPORT.tsv");
    std::set<std::string> families;
    std::string suffix="_cuda_dispatch.h";
    for(auto& path:std::filesystem::directory_iterator(argv[1])) {
        auto file=path.path().filename().string();
        if(file.size()>suffix.size() && file.compare(file.size()-suffix.size(),suffix.size(),suffix)==0)
            families.insert(file.substr(0,file.size()-suffix.size()));
    }
    if(families.empty()) throw std::runtime_error("missing CUDA dispatch declarations");
    std::ofstream out;
    out.exceptions(std::ios::badbit|std::ios::failbit);
    out.open(argv[2]);
    out<<"ATen family\tOpenNPU graph lowering\n";
    int count=0;
    for(auto& name:families) {
        bool match=opennpu::schemas.count(name);
        count+=match;
        out<<name<<'\t'<<(match?"partial":"unimplemented")<<'\n';
    }
    std::cout<<families.size()<<" CUDA header families, "<<count<<" name matches with partial lowering, "
             <<opennpu::schemas.size()<<" OpenNPU graph patterns including composites\n";
} catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
